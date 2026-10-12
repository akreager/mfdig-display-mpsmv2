#!/usr/bin/env python3
"""Single AP recovery trial using a user-owned RAM-only host Wi-Fi profile.
The old installed firmware's first-upgrade protocol is handled automatically.

System Python requires libnm GI bindings. Passwords never enter argv or logs.
The original Wi-Fi is restored and our temporary profile/secret file removed.
No MCU commands, reset, reboot, heater/motor/fan action or safety override.
"""
import argparse
import datetime
import getpass
import hashlib
import json
import os
from pathlib import Path
import subprocess
import uuid
import ipaddress
import ota_update


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('--sha256', required=True)
    parser.add_argument('--credentials', required=True, type=Path)
    parser.add_argument('--output-dir', required=True, type=Path)
    parser.add_argument('--bssid', required=True)
    parser.add_argument('--wifi-interface',default='wlan0',help='explicit test adapter; leaves other Wi-Fi interfaces unchanged')
    parser.add_argument('--operator', required=True)
    parser.add_argument('--allow-host-wifi-switch', action='store_true')
    parser.add_argument('--local-maintenance-enabled', action='store_true')
    parser.add_argument('--idle-heaters-zero', action='store_true')
    parser.add_argument('--execute', action='store_true')
    args = parser.parse_args()
    import re
    if not re.fullmatch(r'[0-9a-f]{64}', args.sha256) or not re.fullmatch(r'(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}', args.bssid):
        parser.error('exact audited image hash and locally identified AP BSSID required')
    if not re.fullmatch(r'[A-Za-z0-9_.:-]{1,15}',args.wifi_interface):parser.error('explicit Linux Wi-Fi interface required')
    if not args.execute:
        print('Offline: explicit local OTA/idle confirmation and host Wi-Fi switch permission required.')
        return
    if not args.operator.strip() or not all((args.allow_host_wifi_switch, args.local_maintenance_enabled, args.idle_heaters_zero)):
        parser.error('execution requires named operator, local OTA entry, idle/heat-off and host Wi-Fi permission')
    image = args.image.read_bytes()
    if hashlib.sha256(image).hexdigest() != args.sha256:
        parser.error('frozen image hash mismatch')
    if args.credentials.stat().st_mode & 0o077:parser.error('AP credentials must remain private')
    manifest = json.loads(args.credentials.read_text())
    ap_only=manifest.get('ap_recovery_wifi_only',False)
    if ap_only:password='';package,_=ota_update.ap_recovery_package(image)
    else:
        key,password=ota_update.credentials(args.credentials)
        package=ota_update.uart_update.ota_package(key,image)
        ota_update.uart_update.verify_ota_package(key,package)
    ap_password = manifest.get('ap_password', password) # CURRENT installed build, not pending candidate
    if not isinstance(ap_password, str) or not 12 <= len(ap_password) <= 63 or len(set(ap_password)) < 8 or any(not 33 <= ord(c) <= 126 for c in ap_password):
        parser.error('invalid private maintenance AP code')
    import gi
    gi.require_version('NM', '1.0')
    from gi.repository import NM, GLib, Gio
    folder = args.output_dir
    folder.mkdir(mode=0o700, exist_ok=False)
    profile = str(uuid.uuid4())
    secret_file = folder / 'network-secret.private'
    previous = None
    created = False
    exit_code = 1
    report = dict(operation='Wi-Fi-only AP recovery trial' if ap_only else 'one-time legacy-protocol OTA transition to Wi-Fi-only recovery',
                  operator=args.operator, image_sha256=args.sha256, image_bytes=len(image),
                  wifi_interface=args.wifi_interface,
                  host='192.168.4.1', bssid=args.bssid, temporary_wifi_uuid=profile,
                  started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                  wifi_switch_attempted=False, ota_attempted=False, ota_committed=False,
                  host_profile_persisted=False, reboot_requested=False,
                  wifi_only_recovery=ap_only,legacy_target_transition=not ap_only,
                  heater_motor_fan_or_thermal_protection_change_requested=False)

    def save():
        with os.fdopen(os.open(folder/'report.tmp', os.O_WRONLY|os.O_CREAT|os.O_TRUNC, 0o600), 'w') as out:
            json.dump(report, out, indent=2); out.flush(); os.fsync(out.fileno())
        os.replace(folder/'report.tmp', folder/'report.json')

    def nm(*values):
        result = subprocess.run(['nmcli', *values], text=True, capture_output=True, timeout=65)
        if result.returncode:
            raise RuntimeError('NetworkManager command failed: ' + result.stderr.strip())
        return result.stdout.strip()

    try:
        save()
        if not nm('-g', 'GENERAL.STATE', 'device', 'show', 'enp0s31f6').startswith('100'):
            raise RuntimeError('Ethernet must stay connected')
        previous = nm('-g', 'GENERAL.CON-UUID', 'device', 'show', args.wifi_interface)
        if not previous or previous == '--':previous=None # new test adapter starts disconnected
        report['previous_wifi_uuid'] = previous; save()
        with os.fdopen(os.open(folder/'payload.private.bin', os.O_CREAT|os.O_EXCL|os.O_WRONLY, 0o600), 'wb') as out:
            out.write(package)
        # nmcli supplies this to its temporary secret agent; not command argv,
        # system keyfile loading, a desktop password prompt, or disk profile save.
        with os.fdopen(os.open(secret_file, os.O_CREAT|os.O_EXCL|os.O_WRONLY, 0o600), 'w') as out:
            out.write('802-11-wireless-security.psk:' + ap_password + '\n')
        connection = NM.SimpleConnection.new()
        setting = NM.SettingConnection.new()
        setting.props.id = 'mpsm-ota-qualification-' + profile
        setting.props.uuid = profile; setting.props.type = '802-11-wireless'
        setting.props.interface_name = args.wifi_interface; setting.props.autoconnect = False
        setting.add_permission('user', getpass.getuser(), None); connection.add_setting(setting)
        wifi = NM.SettingWireless.new()
        wifi.props.ssid = GLib.Bytes.new(b'MPSMV2-maintenance'); wifi.props.mode = 'infrastructure'
        wifi.props.band = 'bg'; wifi.props.channel = 1; wifi.props.powersave = 2
        wifi.props.bssid = args.bssid; connection.add_setting(wifi)
        security = NM.SettingWirelessSecurity.new()
        security.props.key_mgmt = 'wpa-psk'; security.props.psk_flags = NM.SettingSecretFlags.NOT_SAVED
        security.props.pmf = 1 # Disable optional PMF on this temporary legacy ESP client only; WPA2/PSK remains required.
        connection.add_setting(security)
        v4 = NM.SettingIP4Config.new()
        v4.props.method = 'auto'; v4.props.never_default = True
        v4.props.ignore_auto_dns = True; v4.props.route_metric = 600; connection.add_setting(v4)
        v6 = NM.SettingIP6Config.new(); v6.props.method = 'disabled'; connection.add_setting(v6)
        if not connection.verify(): raise RuntimeError('RAM profile invalid')
        client = NM.Client.new(None); loop = GLib.MainLoop(); cancel = Gio.Cancellable.new(); receipt = {}

        def added(client, result, *unused):
            try: receipt['connection'] = client.add_connection_finish(result)
            except Exception: receipt['error'] = 'libnm profile creation refused'
            loop.quit()

        def expired():
            receipt['error'] = 'libnm profile creation timed out'; cancel.cancel(); loop.quit(); return False

        deadline = GLib.timeout_add_seconds(20, expired)
        client.add_connection_async(connection, False, cancel, added, None); loop.run()
        if 'connection' not in receipt: raise RuntimeError(receipt.get('error', 'no profile receipt'))
        GLib.source_remove(deadline); created = True; report['ram_only_profile_created'] = True
        report['wifi_switch_attempted'] = True; save()
        nm('--wait', '45', 'connection', 'up', 'uuid', profile, 'ifname', args.wifi_interface, 'passwd-file', str(secret_file))
        if nm('-g', 'GENERAL.CON-UUID', 'device', 'show', args.wifi_interface) != profile: raise RuntimeError('wrong active Wi-Fi profile')
        addresses = nm('-g', 'IP4.ADDRESS', 'device', 'show', args.wifi_interface).splitlines()
        local = next(str(ipaddress.ip_interface(address).ip) for address in addresses
                     if ipaddress.ip_interface(address).ip in ipaddress.ip_network('192.168.4.0/24'))
        if local == report['host'] or not nm('-g', 'GENERAL.STATE', 'device', 'show', 'enp0s31f6').startswith('100'):
            raise RuntimeError('unexpected local address or Ethernet loss')
        report['local_address'] = local; report['private_ap_connected'] = True; report['ota_attempted'] = True; save()
        print('Identified printer AP connected; one OTA trial.', flush=True)
        result = ota_update.execute(package, password, report['host'],
                                    Path.home()/'.platformio/packages/framework-arduinoespressif8266/tools/espota.py', local, 3232)
        report['ota_return_code'] = result; report['ota_committed'] = result == 0
        exit_code = 0 if result == 0 else 1; save()
    except Exception as error:
        report['error_type'] = type(error).__name__; report['error'] = str(error); save()
    finally:
        if previous and report['wifi_switch_attempted']:
            try:
                nm('--wait', '30', 'connection', 'up', 'uuid', previous, 'ifname', args.wifi_interface)
                report['original_wifi_restored'] = nm('-g', 'GENERAL.CON-UUID', 'device', 'show', args.wifi_interface) == previous
            except Exception as error: report['restore_error'] = str(error); exit_code = 1
        if created:
            try: nm('connection', 'delete', 'uuid', profile); report['ram_only_profile_removed'] = True
            except Exception as error: report['profile_cleanup_error'] = str(error); exit_code = 1
        if secret_file.exists(): secret_file.unlink(); report['private_secret_file_removed'] = True
        report['finished_utc'] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        report['ethernet_still_connected'] = nm('-g', 'GENERAL.STATE', 'device', 'show', 'enp0s31f6').startswith('100')
        save()
    print(json.dumps(report, indent=2))
    return exit_code


if __name__ == '__main__':
    raise SystemExit(main())

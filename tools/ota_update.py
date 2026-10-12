#!/usr/bin/env python3
"""Wi-Fi-only AP recovery packaging, with legacy first-upgrade compatibility.
Execution requires local maintenance/idle confirmation and an identified target.
"""

import argparse
import importlib.util
import ipaddress
import json
from pathlib import Path
import re
import tempfile
import socket as real_socket
import types
import logging
import os
import hashlib
import struct

def ap_recovery_package(image):
    """Image-integrity trailer only; no signing key or separate OTA password."""
    digest=uart_update.validate_image(image)
    return image+hashlib.sha256(image).digest()+struct.pack('<I',32),digest

import uart_update


def credentials(path):
    path = Path(path)
    if path.stat().st_mode & 0o077:
        raise ValueError("credentials file must be private (chmod 600)")
    data = json.loads(path.read_text())
    keyhex = data.get("update_key_hex", "")
    password = data.get("ota_password", "")
    if not isinstance(keyhex, str) or not re.fullmatch(r"[0-9a-f]{64}", keyhex) or not any(bytes.fromhex(keyhex)):
        raise ValueError("invalid provisioned update key")
    if not isinstance(password, str) or not 24 <= len(password) <= 63 or len(set(password)) < 8 or any(not 33 <= ord(c) <= 126 for c in password):
        raise ValueError("weak/invalid provisioned OTA password")
    return bytes.fromhex(keyhex), password


def target(address):
    try:
        host = ipaddress.IPv4Address(address)
    except ipaddress.AddressValueError as exc:
        raise ValueError("host must be one explicitly identified IPv4 address; no discovery/DNS") from exc
    if host.is_unspecified or host.is_multicast or host == ipaddress.IPv4Address("255.255.255.255"):
        raise ValueError("invalid target address")
    return str(host)


def execute(package, password, host, script, local_address, local_port):
    """Called only after CLI authorization gates; tests inject a socket-free module."""
    spec = importlib.util.spec_from_file_location("mpsm_espota", str(script))
    if not spec or not spec.loader:
        raise ValueError("cannot load explicitly selected espota.py")
    espota = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(espota)
    # Early build renders slowly. Repeat ONLY a timed-out pre-auth invitation,
    # before any TCP firmware data exists. The same UDP port is retained; an
    # orphan WAITAUTH state is safely reset by a repeated non-auth invitation.
    # Never retry authenticated image bytes or a possibly committed transaction.
    class InvitationSocket(real_socket.socket):
        def __init__(self,*args,**kwargs):
            super().__init__(*args,**kwargs);self.last_invitation=None
            self.bind((local_address,0))
        def sendto(self,data,address):
            self.last_invitation=(data,address) if data.startswith(b'0 ') else None
            return super().sendto(data,address)
        def settimeout(self,value):
            super().settimeout(max(value,20) if value is not None else value)
        def recv(self,length,*flags):
            for attempt in range(4):
                try:return super().recv(length,*flags)
                except real_socket.timeout:
                    if not self.last_invitation or attempt==3:raise
                    logging.info('Repeating pre-auth OTA invitation; no firmware data sent')
                    super().sendto(*self.last_invitation)
    class TransferSocket(real_socket.socket):
        def settimeout(self,value):
            super().settimeout(max(value,30) if value is not None else value)
        def accept(self):
            accepted,address=super().accept()
            wrapped=TransferSocket(accepted.family,accepted.type,accepted.proto,fileno=accepted.detach())
            return wrapped,address
        def recv(self,length,*flags):
            try:data=super().recv(length,*flags)
            except Exception as error:
                logging.error('OTA transfer receive failed: %s',type(error).__name__)
                raise
            if b'ERROR[' in data or b'ERR:' in data:
                logging.error('OTA device error: %s',data.decode('ascii',errors='replace').strip())
            if not data:logging.error('OTA device closed TCP connection before a result')
            return data
    def socket_factory(family=real_socket.AF_INET,kind=real_socket.SOCK_STREAM,*args,**kwargs):
        if kind==real_socket.SOCK_DGRAM:return InvitationSocket(family,kind,*args,**kwargs)
        return TransferSocket(family,kind,*args,**kwargs)
    espota.socket=types.SimpleNamespace(**{name:getattr(real_socket,name) for name in dir(real_socket)})
    espota.socket.socket=socket_factory
    # Avoid espota.main()/argv/debug option logging: password stays in-process.
    # A private unique filename also prevents espota's '.signed' auto-substitution.
    approved_tmp = os.environ.get("TMPDIR") or ("/tmp/opencode" if Path("/tmp/opencode").is_dir() else None)
    with tempfile.TemporaryDirectory(prefix="mpsm-ota-", dir=approved_tmp) as directory:
        payload = Path(directory) / "payload.bin"
        with payload.open("xb") as output:
            payload.chmod(0o600)
            output.write(package)
        return espota.serve(host, local_address, 8266, local_port, password, str(payload), espota.FLASH)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path, help="raw modern combined application image, not full flash")
    parser.add_argument("--credentials", type=Path, help="private CURRENT installed build JSON; legacy upgrade only")
    parser.add_argument('--ap-recovery',action='store_true',help='physically armed Wi-Fi-only recovery; no OTA password/signing key, checksum-validated image')
    parser.add_argument("--output", required=True, type=Path, help="checked OTA package; refuses overwrite")
    parser.add_argument("--execute", action="store_true")
    parser.add_argument("--host", help="explicitly identified ESP IPv4 address; no default target")
    parser.add_argument("--operator", help="named operator; mandatory for execution")
    parser.add_argument("--idle-heaters-zero", action="store_true", help="independently confirmed idle/no job and both heater targets zero")
    parser.add_argument("--local-maintenance-enabled", action="store_true", help="confirmed physical local OTA/recovery entry after normal boot")
    parser.add_argument("--espota-script", type=Path, default=Path.home() / ".platformio/packages/framework-arduinoespressif8266/tools/espota.py")
    parser.add_argument("--local-address", default="0.0.0.0", help="local TCP listening interface")
    parser.add_argument("--local-port", type=int, default=3232, help="local TCP listening port")
    args = parser.parse_args(argv)
    # Validate authorization BEFORE importing networking code or producing files.
    if args.execute:
        if not args.host or not args.operator or not args.operator.strip() or not args.idle_heaters_zero or not args.local_maintenance_enabled:
            parser.error("execution requires identified host, named operator, idle/heater-zero and local-maintenance confirmations")
        try:
            args.host = target(args.host)
            ipaddress.IPv4Address(args.local_address)
        except ValueError as exc:
            parser.error(str(exc))
        if not 1024 <= args.local_port <= 65535 or not args.espota_script.is_file():
            parser.error("execution requires a valid local port and installed espota.py")
    if args.ap_recovery:
        package,digest=ap_recovery_package(args.image.read_bytes());password=''
    else:
        if not args.credentials:parser.error('legacy signed target requires CURRENT installed credentials; use --ap-recovery only for upgraded AP-only firmware')
        key, password = credentials(args.credentials)
        package = uart_update.ota_package(key, args.image.read_bytes())
        digest = uart_update.verify_ota_package(key, package)
    with args.output.open("xb") as output:
        args.output.chmod(0o600)
        output.write(package)
    print(json.dumps({"mode": "execute" if args.execute else "offline-package", "bytes": len(package), "sha256": digest}))
    if not args.execute:
        return 0
    result = execute(package, password, args.host, args.espota_script, args.local_address, args.local_port)
    if result == 0:
        print("OTA committed; explicit parent/operator reboot remains required. No boot success claimed.")
    return result


if __name__ == "__main__":
    raise SystemExit(main())

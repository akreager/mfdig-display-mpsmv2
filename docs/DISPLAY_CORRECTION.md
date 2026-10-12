# Physical display acceptance failure and correction

## Latest user-directed selection change

e306signedimagecommitted anduserrebooted. User acceptsvisuallymuchcloser/more
responsive, butselectionredrawstilltoo slow; requested2pxoutline andoldselection
clearbefore newselectiondraw. That steershighlightstyle awayfromapproveddemofill.

Newsource0.2.12-outline uses2pxborder-only focus, identicalrowfont/icon/textcolor
acrossfocusstates, no cardfill change. Orderedfocus-only path clearsthe entireold
outlinebefore anynewone, skipsglyph/card rasterization. Confirmationsalsotransition
old-firstacrossmultiple bands; no RGBframebuffer orselection-framequeue added.
ActualHOSTnavigation6832changedpixels/268colorshifts, exactframe/ordering/failure
tests pass. Pixelwork isfarbelowtwofull69×802card fills; targetlatencystillneeds
physicalfeedback. Screenshots/counts in artifacts/native_outline_selection_20261011/.

Auditedimage489856bytes/RAM66020,1664bytesheadroomunderunchanged491520repeatablecap,
hash1e494236bf00975f08cb9bee66168b6c823c280049269e9f43f7ef102cb10d9b. Eightnative
sanitizer +8bridge +3relay/parser suites passphase20261011T160528Z-outline-ordering-final.
UserconfirmedlocalUARTentry fornewtransfer; reportdisplay_outline_transfer_20261011.json
recordsoutcome. Commit/explicitreboot/physicaloutline response/direction/password
acceptancemustbechecked beforecallingthiscorrectionfullyqualified.

The first stage10 native display was signed/committed and rebooted, but user
acceptance failed: visual layout unlike approved design, encoder direction reversed,
updates extremely slow. Prior host tests proved only their own raster model, not
visual parity or target responsiveness. Do not describe that build as qualified.

## Corrected source

- Layout follows the approved demo: headericon/title/status, rounded69px cards at
 91/168/245/322, print3cards at153/230/307, large numeric controls, neutral/risk
  confirmation panels and fixed single-line Hotend→Bed→Filament footer.
- English DejaVu sans fallback glyphs reside in flash. Three bounded bitmap faces,
  four coverage levels;44px bold and compact32/42px regular plus105px numeric reuse.
  Lower-resolution regular glyphs are scaled, not identical antialiasing to the
  browser. No on-device font engine, full framebuffer or heap glyph cache.
- Physical V2 encoder sign reversed once at the input boundary. CW means positive
  across menus/numbers/motion, not independently patched in each control. ISR remains
  audited IRAM/no calls. Two-second/8-second/12-second holds remain separated.
- Same-color pixel runs retain HC164 outputs but send every acceptance strobe.
  HSPI quick idle polls avoid a clock call per word; stuck-bus timeout retained.
  Foreground painting has32row/4ms limit then yields to input/UART/SDK; SPI stays10MHz.
- Password launcher and scoped2s tools expose Show Password/Hide Password. Visibility
  is local to the editor, masked by default, reset on leaving/Done/Cancel/new entry.
  Shows newest26characters of long revealed entries. No printer commands, radio
  connection, web response or logs expose the text through this toggle.

## Evidence and limits

Final image488400bytes/staticRAM65928 of81920, hash
`e306204459eba13bf45c61adc1b38f3f948d80dbce469a981e66f93470ee4119`.
Unchanged repeatable480KiB limit leaves3120bytes image headroom; initial199KiB font
attempt failed this guard and was not flashed. Finalbitmap30588bytes plus metrics,
verified flash-resident. The update/preservation/ISR audit passes.

SevenASan/UBSan suites and8actualbridgevariants pass finalphase
`20261011T060727Z-displayfix-final-font`. Actualdriver/HSPI/bitbang tests preserve
strobes, color ordering, bounds, failure behavior, timeouts and physical sign mapping.
ActualC++ controller/raster screenshots in `artifacts/native_display_correction_final_20261011/`
are HOST screenshots, not photographs. Main fullframe409920pixels now needs7543
SPIcolor shifts; this is98.16% fewer shifts, **not measured target latency**.
Password screenshots/tests use explicit dummy credentials only.

Signed localUART transfer uses frozen privateimage and durable progress. Default
USBcarrier pacing5ms remains; explicit2ms has32closed-relay maximum-carrier parsed/
refused trials as independent receive-path evidence, not proof of fulltransfer.
No upload retry, remote maintenance entry, automatic reboot or heater/motion test.

Before accepting correction: inspect transfercommit report, explicitly click wheel
to reboot, verify visual structure/CW navigation and numeric increase, menu response
latency, password Show/Hide plus2s entry behavior, both fresh heater readings/targets,
and retained locally armed signed updater. Pending checks must remain pending.

## Conditional new transfer after diagnostic observation

Diagnostic motion28ca is installed withprotections unchanged. Two300s nativeQ0/
M105observations each295samples showmask0, nofirstfault/invalidsamples, coldheaters
off. User confirmsfanstopped/stayedstopped duringlocalUARTentry. Thisdoesnotexplain
the earlier fanfault orqualify rarefault-free operation. User explicitlyauthorized
correcteddisplaytransfer undercontinuousguard without reset/flagclear; heater/motion
testing remainsblocked. Report displayfix_transfer_r3_20261011.json recordsoutcome,
includingactualguard_before andguard_after_failure ifitfails. Noautomaticreboot.

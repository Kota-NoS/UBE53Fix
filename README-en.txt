UBE53Fix 1.0.0

Stockings disappear when you equip a top? A gap opens in the lower abdomen when you put on a leg accessory? UBE53Fix is an SKSE plugin that automatically handles supported slot 53 conflicts between UBE bodies and clothing.

R3 fixes a gap in the lower abdomen that could appear when wearing slot 52 underwear with leg accessories. If the mesh lacks slot information, the plugin checks the armor records and compares the original and UBE meshes to identify supported clothing.

What it does
The plugin checks armor records and mesh partitions to decide when to adjust the body and clothing together. It recognizes accessories using slot 53 alone, items using 53 alongside other slots, and some torso meshes with the skin merged into slot 32. It rechecks visibility after loading a save and supports eligible UBE teammates.

Use your existing UBE meshes and saved outfits. No per-outfit registration, ESP or NIF edits, or extra BodySlide build is needed for this fix.

Requirements
- Windows Skyrim Special Edition, SKSE64 and Address Library for SKSE Plugins matching your game executable, and UBE.
- UBE meshes for your outfits. Build them first if the outfit requires BodySlide.
- Outfit Gallery (OG) and The New Gentleman (TNG) are optional. OG overlays require an OG build with the integration API.

Runtime coverage
One DLL targets the five versions below. Runtime selection and four Address Library lookups were tested for each version. Check the requirements of your other mods separately. VR is unsupported.

- 1.6.1170 (SKSE 2.2.6) — tested applying, switching and removing OG overlays. Fixed a case where real clothing in slot 52 and an empty female model from the official UBE addon blocked torso and leg corrections.
- 1.5.97 (SKSE 2.0.20) — earlier build only. Startup and initialization confirmed. The outfits tried may not have triggered a correction.
- 1.7.104 (SKSE 2.3.1) — earlier build only. DLL loading confirmed. UBE records were unavailable in the test setup, so the guard skipped corrections.
- 1.6.640 and 1.6.1179 (GOG) — automated checks only.

Installation and removal
1. Exit Skyrim. Disable older copies of UBE53Fix and any diagnostic INI overrides.
2. Install UBE53Fix-1.0.0-R3-MO2.zip in Mod Organizer 2. Keep the included DLL and INI together.
3. Launch through SKSE. To check an affected outfit, equip the top and leg piece in both orders, then remove each piece separately. Check the skin and both items.

Restart Skyrim after rebuilding meshes. To uninstall, exit Skyrim and disable the mod.

Limitations and known issues
- Missing meshes and items that cannot be equipped together are outside the scope of this fix. A brief visual delay can occur after loading or changing outfits.
- Testing focused on female UBE characters. Male UBE support targets clothing with shared models. Male UBE followers are untested. Custom follower frameworks may prevent teammate detection.
- With the official UBE TNG addon active on a female character, an OG full-body overlay may show clipping or hide pants depending on the underlying equipment. Remove the overlay and try normal equipment.
- Changing sex in game can leave TNG visuals in an inconsistent state. Exit the game and load a save from before the change.
- Some adjustments affect shared armor addon records and may affect other actors wearing the same torso.

Reporting a problem
Exit Skyrim, open SKSE\Plugins\UBE53Fix.ini and change Diagnostics=0 to Diagnostics=1 under [Fix]. Restart, reproduce the problem and exit. Before launching again, copy My Games\Skyrim Special Edition\SKSE\UBE53Fix.log from Documents. Check for diagnostics=true and restore Diagnostics=0. Review the log for private information before sharing.

The release identifies itself as 1.0.0 Ni52Test1 in the log. Include your game and SKSE versions, player or follower, outfit names, equipment order, normal equipment or overlay, TNG setup, expected result and actual result.

Source and credits
Source code, build instructions and licenses are available on GitHub.
https://github.com/Kota-NoS/UBE53Fix

 Thanks to the developers of SKSE, CommonLibSSE-NG, Address Library, UBE and the libraries listed in the archive.

Settings under [Fix]
Followers=0 disables follower support. MaleUBE=0 disables corrections for male actors. Keep LegacyReservations=0 to leave legacy global changes off. Restart after changing the INI.



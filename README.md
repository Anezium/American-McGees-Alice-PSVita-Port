# American McGee's Alice: Reconstructed Source

A reconstruction of the source code of American McGee's Alice, decompiled from the 2011 Windows release of the game. It builds `alice.exe`, `cgamex86.dll` and `fgamex86.dll`.

The goal is to preserve the game and let the community study, fix and mod its code.

The [PlayStation Vita port](vita/README.md) runs this engine, client and game
on the handheld using native GXM at 960 × 544. See the port notes for private
game data, controls, build instructions and test coverage.

## How It Was Rebuilt

The code was reconstructed from the 2011 binaries. The files, names and layout follow the original source tree as closely as possible, so it reads like the game's own code. This was made possible by:

- The [Quake III Arena source](https://github.com/id-Software/Quake-III-Arena), which the engine is based on.
- The Heavy Metal: FAKK2 SDK source, from Ritual's earlier game on the same engine.
- The symbols of the Mac version of Alice, for the function names.
- The `renderer.lib` that shipped with the 2011 release.

## Fixes

On top of the original code, this repository includes the fixes from [VorpalFix](https://github.com/Wemino/VorpalFix) ported to the source, along with many more, as working on the code directly makes fixing issues much easier than patching the released game. Changes to the game and the engine are kept small on purpose. The fixes address bugs, modern displays, input and stability without altering the original game's artistic vision, so the game should play and feel the same.

It is still a 32-bit OpenGL game. A 64-bit build would require replacing the Miles Sound System library (`mss32.dll` is 32-bit only).

To get the game exactly as it was, check out the first commit: it contains the reconstruction with no changes. Like the 2011 `alice.exe`, it quits unless launched with the `-RunningFromAlice2` option.

## What You Need

- Visual Studio 2008 SP1 (the compiler the game was built with) or Visual Studio 2026.
- Python 3.
- 7-Zip, for the data fixes.
- A copy of the 2011 release of the game, which came with Alice: Madness Returns on PC.

The game's assets aren't included in this repository. The models, textures, sounds, videos and even the icon of the exe all come from your installation.

## Building

1. Keep a copy of your original `alice.exe`.
2. Extract the icon, console background and loading pictures from it:
   ```
   python extract_assets.py "path\to\original\alice.exe"
   ```
3. Open `vs2008\alice.sln` (or `vs2026\alice.sln`) and build `Release|Win32`.
4. Copy `alice.exe`, `cgamex86.dll` and `fgamex86.dll` from the `Release` folder next to the solution into the game's folder.

## Data Fixes

Some fixes are in the game data (scripts, menus, subtitles, configs) under `paks\`. The steps below install them.

1. Run `paks\make_release_pk3.bat`. A few images come from VorpalFix and aren't included in this repository, and the script lists which ones to take from its paks.
2. Copy the `base` folder it creates on your Desktop into the game's folder.
3. Fix the texture paths of the 2011 models. This edits `pak5_mod.pk3`, so back it up first:
   ```
   python paks\fix_pak5_mod.py "path\to\game\base\pak5_mod.pk3"
   ```

## License

The code is licensed under the GNU GPL v2, the same license as the Quake III Arena source it builds on. See `COPYING.txt`.

## Changes from the Original

The main differences from the first commit. There are many more fixes than listed here, as listing them all would be too much. Each fix has its own commit with more details. Entries marked (Quake III 1.32) are ported code from the Quake III Arena 1.32 source, which is newer than the engine Alice was built on.

---

### Screens and Windows

- **Field of View Correction**  
  Widescreen displays get a wider field of view that keeps the 4:3 vertical view.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/fov_original.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/fov_fixed.jpg"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">Fixed</td>
    </tr>
  </table>
</div>

- **Menu, HUD and FMV Aspect Ratio**  
  Menus, the HUD and videos keep their 4:3 aspect ratio on widescreen displays instead of stretching.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/menu_original.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/menu_fixed.jpg"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">Fixed</td>
    </tr>
  </table>
</div>

- **Letterbox Toggle**  
  `ui_letterbox 0` zooms cutscenes in instead of showing black bars.

- **Borderless Window**  
  New borderless window option (`r_noborder`). At the desktop resolution, it works as borderless fullscreen.

- Restored the title screen from the console version before the main menu. It is skipped on displays wider than 2:1, and always with `ui_skiptitle 1`.

- The game now starts in fullscreen at the desktop resolution when there is no config yet.

- The game is now DPI aware.

- Gamma is now applied to the game window only instead of the whole desktop.

---

### Graphics Options and Frame Rate

- **MSAA and Supersampling**  
  Adds MSAA (`r_multisamples`, up to 16x) and 2x supersampling (`r_supersample`). Supersampling turns itself off when the driver can't support it.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/msaa_off_zoom.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/msaa_on_zoom.jpg"></td>
    </tr>
    <tr>
      <td align="center">MSAA Off</td>
      <td align="center">MSAA Anti-Aliasing (4x)</td>
    </tr>
  </table>
</div>

- **Texture Filtering**  
  Adds anisotropic filtering (`r_textureAnisotropy`) and enables trilinear filtering by default.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/aniso_off_zoom.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/aniso_on_zoom.jpg"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">Trilinear and Anisotropic Filtering (16x)</td>
    </tr>
  </table>
</div>

- **Maximum Model Detail**  
  Models always render at their highest level of detail (LOD), regardless of distance.

- The frame limiter now hits the exact `com_maxfps` value and sleeps instead of keeping the CPU busy.

- The game now sleeps while minimized instead of rendering at full speed.

- The frame rate list in the Options menu now goes up to 360 FPS and keeps a custom `com_maxfps` value.

---

### Rendering

- Cracks between faces are now closed when a map or a model loads.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/crack_original_zoom.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/crack_fixed_zoom.jpg"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">Fixed</td>
    </tr>
  </table>
</div>

- Curved surfaces are now stitched together so their shared edges don't crack (Quake III 1.32).

- Fixed seams at the edges of sky boxes, lightmaps, fog and videos.

- Fixed distant scenery showing through past the end of the fog.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/fog_original_zoom.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/fog_fixed_zoom.jpg"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">Fixed</td>
    </tr>
  </table>
</div>

- See-through and fading models are now fogged like the rest of the scene.

- Explosion glows now stay steady in fog (Quake III 1.32).

- Fixed characters losing their shading whenever a dynamic light is in view.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/shading_original_zoom.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/shading_fixed_zoom.jpg"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">Fixed</td>
    </tr>
  </table>
</div>

- Fixed models turning completely black where the map has no lighting around them, such as the Demon Dice.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/dice_original_zoom.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/dice_fixed_zoom.jpg"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">Fixed</td>
    </tr>
  </table>
</div>

- Characters smoothly fade between light and shadow instead of switching instantly.

- Props are now lit the same way as the character holding them.

- Fixed props turning white when the character holding them is hurt.

- Dynamic lights now fade out at their radius on characters.

- Dynamic lights now fade in fog, and doors and platforms get every dynamic light that reaches them.

- Fixed large, animating and stretched models vanishing at the edges of the view.

- Fixed sprites overlapping in the wrong order.

- Fixed an invisible Cheshire Cat cutting its shape out of see-through surfaces.

- Fixed objects behind Alice being hidden even when the camera can see them.

- Shadows, reticles and decals now show in mirrors and camera portals.

- Screenshots and save pictures now come out right at any window size.

- Screenshots no longer overwrite older ones (Quake III 1.32).

---

### Effects

- Effects now spawn, move and grow at the same rate at every frame rate.

- Distant particles are no longer hidden by default.

- Raised the particle limit.

- Earthquakes now fade out.

- Fixed map objects not playing their animation when the map sets it before their model.

- Fixed decals sticking to invisible triggers and hidden objects.

- Fixed decals and shadows breaking apart on angled and curved surfaces.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/decal_original_zoom.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/decal_fixed_zoom.jpg"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">Fixed</td>
    </tr>
  </table>
</div>

- Fixed marks appearing on the sky.

- Impact marks now stick to doors and other moving parts.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/door_original_zoom.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/door_fixed_zoom.jpg"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">Fixed</td>
    </tr>
  </table>
</div>

- Twice as many marks are now kept, and shadow marks fade out.

- The Looking Glass now plays its reappear effect.

---

### Camera

- Reduced camera smoothing for better responsiveness with high-DPI mice (`cg_camerascale` now defaults to 0.315 instead of 0.2).

- The third-person camera now follows fast turns instead of flipping back.

- Fixed the camera slipping through curved and thin surfaces.

- Fixed camera glides flipping around or jumping halfway on their first frames.

- The swim camera now stays during attacks, weapon changes and pain under water.

- Alice's movement is now drawn smoothly at camera cuts, teleporters, platforms and moving creatures.

---

### Alice's Movement

- Slides now take the same time at every frame rate.

- Fixed her speed along walls on slopes changing at high frame rates.

- Fixed her hanging in the air from swinging pendulums or from platforms carried by moving parts.

- Sinking objects and falling platforms now stop at their limit instead of snapping back through her.

- Sinking platforms now sink at the same speed at every frame rate.

- Steam vents now slow her the same at every frame rate, and she floats as soon as the steam lifts her.

- Rotated objects like the fallen column in Wholly Morel Ground now have their real collision (Quake III 1.32).

- The jump key is now ignored while she is frozen or in a cutscene.

- She now keeps hold of a rope she grabs while the jump key is still held.

---

### Combat, Weapons and Enemies

- Will regeneration on Easy and Medium is now the same at every frame rate.

- Fixed the Rage Box multiplying the damage Alice takes from hazards and her own blasts.

- Props Alice holds are now removed when an animation is cut short.

- The Ice Wand spray and the Croquet Mallet's lightning now stop when an attack is cut short.

- The croquet ball now works with the Target Reticle off.

- Fixed homing attacks locking onto the summoned Cheshire Cat or hidden story characters.

- Demon Dice are now refunded only once when they fall into a pit.

- Fixed dice demons turning on Alice because of the summoned Cat instead of attacking real enemies.

- The right Demon Dice card now shows after a load.

- Fire Snarks killed with the Ice Wand now finish dying and disappear, instead of staying in the level looping their last animation.

- Enemies that fall into a pit now count as kills.

- A pit fall now finishes during a Deadtime Watch freeze.

- Fixed Will essences turning into ones that can't be collected.

- Snarks now steer around what blocks them.

- Hidden ambush enemies now stay asleep after a save.

- Fixed enemies running in place at jumps they can't reach.

- Enemies now attack again after a jump, a door or a wait at a ledge.

- Fixed the hit boxes of hidden characters blocking shots.

---

### Cutscenes

- Skipping a cutscene now stops the spoken line, its subtitle and the lip-sync.

- Skipping a cutscene now leaves the level the same as watching it.

- Every camera cut is now a clean cut.

- Demon Dice demons now stay out of cutscenes.

---

### Saving and Loading

- Saves are now built in memory and written to disk in a single operation, so saving hitches less.

- Fixed damaged saves and save pictures ending the game.

- Fixed a crash when loading saves made during an attack.

- Saving is now disabled while Alice falls to her death.

- Lamps now keep their lights after loading a save.

- Dialog and sounds that start while a save finishes loading now play.

- Fixed a quick load carrying old sounds into the loading screen.

- Save times now show in local time, and saves dated after 2038 no longer crash the game.

- Deleting a save now keeps the save list on the same page.

- The My Games folder is now found under any user name.

---

### Sound and Music

- Sounds with several variants now pick a random one instead of not playing at all.

- Sounds now load at full quality by default.

- The Options menu no longer restarts the sound system.

- The lowered music volume now comes back after a video restart or a load from another map.

- Music restarted during a cutscene now keeps the cutscene's volume.

- Fixed the swim loop restarting on weapon changes or pain.

- The menu hover sound now plays when selecting with the keyboard or a controller.

---

### Subtitles and Text

- Fixed the placement of subtitle lines.

- Fixed typos and missing spaces in English, French, German and Spanish subtitles and menus.

- Added missing Cheshire Cat subtitles in French, German and Spanish.

- Rebuilt the dubbed Red Queen's lip-sync from the German, French and Spanish voices.

- Fixed the Spanish level names.

---

### Menus and HUD

- **Extra Settings Menu**  
  Adds a settings page for the new options.

<div align="center">
  <table>
    <tr>
      <td width="100%"><img style="width:100%" src="screenshots/settings.jpg"></td>
    </tr>
    <tr>
      <td align="center">Extra Settings Menu</td>
    </tr>
  </table>
</div>

- **Console-Style HUD Layout**  
  `ui_consolehud 1` positions the HUD and the quicksave icon as in the console versions.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="screenshots/consolehud_off.jpg"></td>
      <td width="50%"><img style="width:100%" src="screenshots/consolehud_on.jpg"></td>
    </tr>
    <tr>
      <td align="center">PC HUD Position</td>
      <td align="center">Console HUD Position</td>
    </tr>
  </table>
</div>

- **Original Intro Videos**  
  `ui_introvideos 1` plays the EA and Rogue logo videos like the 2000 release.

- **Native Cursor Size**  
  `ui_scalecursor 0` draws the menu cursor at its native size.

---

### Mouse and Keyboard

- **Raw Mouse Input**  
  Raw mouse input (`in_rawinput`), with a fallback to the Windows mouse when it reports absolute positions.

- **Mouse 4 / Mouse 5 Support**  
  Mouse buttons 4 and 5 now work.

- Alt+F4 now quits the game.

- The mouse is now released while the window is in the background, and clipped to its monitor.

- The key under Escape opens the console again on every keyboard layout, without garbling the first letter typed in it.

- Keys now work while an Asian input method is active.

- Reduced input lag with the frame cap on.

- Mouse movement, clicks and keys made during a pause no longer act when the game resumes.

- The click that brings the window back no longer attacks.

- Fixed held Escape, Enter, Alt+Enter and Space repeating.

- Mouse movement made during a freezing cutscene no longer turns Alice when it ends.

---

### Controller

- The menus now switch to the console layout while a controller is used.

- Press a D-pad direction while holding the left stick in to save the current weapon to it, then press that direction to swap to the weapon. Clicking the right stick recenters the view.

- The controller picture's LB and RB labels now match the binds.

---

### Engine and Stability

- **Language Selection**  
  The `language` cvar picks the game language at startup.

- **Toggle Remastered Models**  
  `fs_remasteredmodels 0` skips `pak5_mod.pk3` and its 2011 models.

- The game no longer needs to be launched from Alice: Madness Returns.

- Quitting no longer launches Alice: Madness Returns by default. With `launchalice2` on, it launches only when its path exists.

- No network sockets are opened by default.

- Hardened the engine against bad packets, servers, files and saves.

- Every pk3 in the language folder now loads.

- Levels load a bit faster (Quake III 1.32).

---

### Source and Tools

- The fixed game data is under `paks\`, with a script to pack it and one to fix the texture paths in `pak5_mod.pk3`.

---

### New Cvars

| Cvar                  | Default | Description                                                                                                  |
| --------------------- | ------- | ------------------------------------------------------------------------------------------------------------ |
| `r_multisamples`      | 4       | MSAA samples, 0 turns it off                                                                                 |
| `r_supersample`       | 1       | 2 renders at twice the resolution and scales down                                                            |
| `r_textureAnisotropy` | 16      | Anisotropic filtering level                                                                                  |
| `r_noborder`          | 0       | Borderless window                                                                                            |
| `in_rawinput`         | 1       | Raw mouse input                                                                                              |
| `ui_letterbox`        | 1       | Black bars in cutscenes, 0 zooms in instead                                                                  |
| `ui_consolehud`       | 0       | Places the HUD like the console versions on widescreen displays                                              |
| `ui_scalecursor`      | 1       | 0 draws the menu cursor at its native size                                                                   |
| `ui_skiptitle`        | 0       | Always skips the title screen                                                                                |
| `ui_introvideos`      | 0       | Plays the EA and Rogue logo videos like the 2000 release                                                     |
| `fs_remasteredmodels` | 1       | 0 skips `pak5_mod.pk3` and its 2011 models                                                                   |
| `language`            | Empty   | `int`, `fra`, `deu` or `esn`. Empty keeps the `-FRA`, `-DEU` or `-ESN` launch option, or English without one |

### Changed Defaults

`com_maxfps 85`, `r_swapInterval 1`, `r_textureMode GL_LINEAR_MIPMAP_LINEAR`, `r_lodbias -2`, `r_lodCurveError 4096`, `r_shaderlod 1`, `r_primitives 2`, `r_roundImagesDown 0`, `cg_camerascale 0.315`, `cg_particledistanceratio 0`, `s_khz 44`, `s_loadas8bit 0`, `s_milesdriver software`, `net_noudp 1`, `net_noipx 1`.

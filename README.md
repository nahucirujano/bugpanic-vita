# Mushihimesama Bug Panic for PlayStation Vita

<img width="4096" height="3072" alt="IMG_20261222_211040" src="https://github.com/user-attachments/assets/2c6b9d71-e553-4383-8b05-516b859952d0" />

An unofficial PlayStation Vita port of iOS **Mushihimesama Bug Panic** (CAVE, 2010, version 1.0.7).

The port runs the original iOS game code on the Vita through a custom loader that recreates the parts of iOS the game needs. Play with twin sticks and buttons or with the touch screen, just like on the iPhone, with side bezels and an options menu for the physical controls.

> This project contains **no game files**. You need your own copy of the iOS game.

## Features

<p align="center">
   <img width="255" alt="shot_022" src="https://github.com/user-attachments/assets/988f8674-be73-481a-b529-f081f653f5ed" />
  <img width="255" alt="shot_001" src="https://github.com/user-attachments/assets/414dd3a0-29ea-4059-8790-11593fd45e3f" />
  <img width="255" alt="shot_003" src="https://github.com/user-attachments/assets/72d1d394-da80-4804-ac83-bcf522de3d03" />
</p>

* **Full game:** Adventure mode (5 worlds, with their stories), Normal and Hard, Score Trials, and Jigsaw Puzzle.
* **60 FPS.** During gameplay the CPU runs at **444 MHz**, an official Vita clock speed (no overclocking plugin needed). Menus run at 333 MHz.
* **Twin-stick controls:** the left stick moves Reco and the right stick moves an aim cursor; hold R to charge a Burst Seed and sweep the cursor over enemies to mark them, release to throw.
* **Touch screen always works**, as on the iPhone. The on-screen sticks hide while you use the physical sticks and come back when you touch the screen.
* **Options Menu** (press SELECT):

  * **LOCK ON / DIRECT** and **CHARGE BUTTON**: assign them to any of × ○ □ △ L R.
  * **AIM SENSITIVITY:** Slow, Medium (default) or Fast cursor speed.
  * **RETICLE COLOR:** white, red, yellow, green, cyan or black for the aim cursor and the charge reticle (useful in the ice world). The gold LOCK ON mark keeps its color.
* **Screenshots:** **L + R + SELECT** saves a PNG to `ux0:data/bugpanic/shots/`.
* **LiveArea Manual:** 13 pages covering story, controls, Burst Seeds, scoring, modes and options.

## Controls

<p align="center">
v<img width="255" alt="shot_013" src="https://github.com/user-attachments/assets/3193f338-edbd-40a4-87de-b70247466caa" />
  <img width="255" alt="shot_006" src="https://github.com/user-attachments/assets/b49cdf75-0349-49b8-bf35-6eee62e8eb53" />
  <img width="255" alt="shot_014" src="https://github.com/user-attachments/assets/f348ffed-7340-4a66-ade0-bf43efdc1a44" />
</p>

Default buttons. LOCK ON / DIRECT and CHARGE BUTTON can be changed in the Options Menu.

|Button|In play|
|-|-|
|Left stick|Move Reco|
|Right stick|Move the aim cursor|
|R (hold)|Charge a Burst Seed; release to throw it at the cursor|
|L|LOCK ON / DIRECT|
|START|Pause|
|SELECT|Options Menu|
|L + R + SELECT|Screenshot|

|Screen|Buttons|
|-|-|
|Menus and world map|Stick or d-pad: move the pointer; × touches where it points.|
|Pause|START or ○: Resume.|

* While charging, the cursor keeps moving: pass it over enemies to mark them, or hold it on a big enemy to mark it up to three times, as with a finger on the iPhone.
* The game's own touch controls (FIXED, FREE and AUTO-CORRECT sticks) work too.
* Settings are saved in `ux0:data/bugpanic/options.txt`.

## Requirements

<img width="3072" height="4096" alt="IMG_20261222_212528" src="https://github.com/user-attachments/assets/67311c79-f059-4490-bd9a-126dfc834f35" />

* A PlayStation Vita with HENkaku / h-encore / Ensō. Tested on PCH-2000 and PCH-1000, both on firmware 3.60 with Ensō.
* **kubridge v0.3.1 Hotfix by bythos14** installed (`ur0:tai/kubridge.skprx` listed under `*KERNEL` in `ur0:tai/config.txt`).
* **libshacccg.suprx** extracted to `ur0:data/` (required by vitaGL).
* Your own copy of **Mushihimesama Bug Panic 1.0.7 for iOS** (`.ipa`). The game executable inside it must be decrypted.

  * Apps downloaded from the App Store are locked to the Apple account that bought them (FairPlay encryption), and that locked code cannot run on the Vita.
  * The port checks this on first launch and tells you if your copy is encrypted or a different version.

## Installation

<img width="3072" height="4096" alt="IMG_20261222_212559" src="https://github.com/user-attachments/assets/41b8553f-7f35-4aef-9eb4-41693339e4be" />

No PC tools are needed: the port prepares the game files by itself on the first launch.

1. **Extract the IPA.** It is a ZIP file: rename it to `.zip` if needed and extract it. Inside, open `Payload/BUG PANIC.app/`.
2. **Copy the game data.** Copy the whole contents of `BUG PANIC.app/` to `ux0:data/bugpanic/app/` on your Vita (for example with VitaShell over USB or FTP). **Important:** if using FTP with apps like FileZilla go to Transfer → Transfer type → Binary (or Settings → Transfers → File Types → uncheck "Treat files without extension as ASCII file").
3. **Install the VPK.** Install `MushihimesamaBugPanic_1.0.vpk` with VitaShell.
4. **Launch** Mushihimesama Bug Panic from the LiveArea. On the first launch the port converts the game executable into `game.bin`. This takes a few seconds and only happens once.

The final layout on your memory card should be:

```
ux0:data/bugpanic/
├── app/              (contents of BUG PANIC.app, copied by you)
├── game.bin          (created on the first launch)
├── Documents/        (save data, created automatically)
├── options.txt       (created automatically)
└── log.txt           (created automatically)
```

If something goes wrong, the error is shown on screen and saved in `ux0:data/bugpanic/log.txt`.

## Custom bezel (optional)

The bezel is included in the VPK. To use your own artwork, place a PNG named `bezel_menu.png` in `ux0:data/bugpanic/`; it takes priority over the built-in one. It is 960×544; the game covers x 72–887, leaving 72 px of artwork on each side. The image is drawn without transparency, so give it a solid background.

## How the port works

<p align="center">
  <a href="https://www.youtube.com/watch?v=QDOexF3SwTU">
    <img width="640" alt="Watch Gameplay Video on YouTube" src="https://github.com/user-attachments/assets/9dbc0b66-c63d-4e8d-adca-f27c0da38713" />
  </a>
  <br>
  <em>Click the image above to watch 60 FPS gameplay on YouTube</em>
</p>

Mushihimesama Bug Panic for iOS is an ARMv7 program written in Objective-C, using OpenGL ES 1.1, OpenAL and UIKit. The Vita has the same CPU architecture (32-bit ARMv7), so the original machine code runs natively. The port rebuilds the environment around it.

* **Loader.** On the first launch the port extracts the iOS executable and converts it into a simple image (`game.bin`). This executable was built without relocation data, so the port carries its own table of the 68,891 addresses that must be moved, rebuilt from an analysis of the game. The loader maps the image into executable memory through kubridge, applies the relocations and connects every import to a Vita implementation.
* **Objective-C runtime.** A small, thread-safe Objective-C runtime reads the game's own classes, methods and selectors and handles message sending, retain/release and autorelease pools.
* **Faster message sending.** Bug Panic sends tens of thousands of Objective-C messages per frame when the screen fills with enemies and chain combos. Every message call in the game's code gets its own small cache that remembers which method it reached last time, and the hottest loops (bomb collisions, the nearest-enemy search of LOCK ON) are replaced by native code that does exactly the same work. This removed the slowdowns the port added in the big combos.
* **iOS frameworks.** The parts of Foundation, UIKit (including scroll and text views for History), CoreGraphics, QuartzCore and AudioToolbox that the game uses are reimplemented in C.
* **Graphics.** The game's OpenGL ES 1.1 calls go through **vitaGL**. The game draws its 480×320 screen into an offscreen buffer, which the port scales once to 816×544 on the Vita screen, with the bezel on both sides.
* **Physical controls.** The game was made for touch only. The port feeds the sticks and buttons into the game's own touch handling, as virtual fingers on its touch sticks and aim area.
* **Audio.** Music and sound effects go through OpenAL, mixed at 48 kHz in software on their own CPU core, costing well under 1 ms per frame.

## Known limitations

* **Bug Battle (two players over Bluetooth) is not available for now.** Choosing it returns to the menu. It is planned for a future update.
* Online features (OpenFeint, Game Center, Cave World, news) do not work: their servers no longer exist. Their buttons do nothing.
* Taking a screenshot pauses the game for a second or two while the PNG is saved.

## Changelog

### 1.0

* First release.

## Credits

* **Mushihimesama Bug Panic** © 2010 CAVE CO., LTD. All rights reserved. This is an unofficial, non-commercial fan project, not affiliated with or endorsed by CAVE.
* **VitaSDK** and the Vita homebrew community.
* **vitaGL** by Rinnegatamante.
* **kubridge** by bythos14.
* **stb\_image, stb\_truetype and stb\_image\_write** by Sean Barrett (public domain / MIT).
* **Fonts:** Liberation Sans Bold (SIL Open Font License) and IPAGothic (IPA Font License); license files are included in the VPK.
* **touchHLE**, used as a reference to compare the port's behaviour with the original game.
* Port by nahucirujano.

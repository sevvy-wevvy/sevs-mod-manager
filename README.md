<h1 align="center">🐒 Sevs Mod Manager 🐒</h1>

<p align="center">
<b>I made this because i hate every other one. It does Gorilla Tag, lots of other unity games, Geometry Dash and a bunch of godot games, on Linux, Windows and Mac.</b><br><br>
Do you like this project? If so, please let me know! <a href="https://sevvy-wevvy.com/discord">Discord</a>
</p>

<div align="center">
 <img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/prev.png?raw=true" width=70% height=auto</img>
</div><br>

<p align="center">
  <a href="https://github.com/sevvy-wevvy/sevs-mod-manager/releases">
    <img src="https://img.shields.io/github/downloads/sevvy-wevvy/sevs-mod-manager/total?label=Downloads&style=for-the-badge" alt="Downloads">
  </a>
  <a href="https://sevvy-wevvy.com/discord">
    <img src="https://img.shields.io/discord/1398944180079689728?label=Discord&style=for-the-badge" alt="Discord">
  </a>
  <a href="https://goome.wtf"><img src="https://goome.wtf/badges/made-with-goome-for-the-badge.svg" alt="made with goome"></a><br>
  <a href="https://sevvy-wevvy.com/donate" target="_blank">
    <img src="https://img.shields.io/badge/Support%20-Me-5B5BFF?style=for-the-badge&logo=gift&logoColor=white" alt="Support Me" width="100">
  </a>
</p>

<details open>
<summary align="center"><b>⬇️ Easy Install ⬇️</b></summary>

<h3 align="center">🐧 Linux &nbsp;·&nbsp; 🍎 Mac</h3>

```sh
curl -fsSL https://raw.githubusercontent.com/sevvy-wevvy/sevs-mod-manager/main/install.sh | sh
```

<h3 align="center">🪟 Windows (PowerShell, not cmd)</h3>

```powershell
irm https://raw.githubusercontent.com/sevvy-wevvy/sevs-mod-manager/main/install.ps1 | iex
```

<h3 align="center">🏹 Arch Linux</h3>

<p align="center">The Linux line works on Arch too. If you want pacman to own it, build the package from source:</p>

```sh
mkdir smm && cd smm && curl -fsSLO https://raw.githubusercontent.com/sevvy-wevvy/sevs-mod-manager/main/packaging/PKGBUILD && makepkg -si
```

<p align="center">
Run the same line again any time to update.<br>
Linux and Mac put it in <code>~/.local/bin/smm</code>, Windows in <code>%LOCALAPPDATA%\SevsModManager</code> with a start menu entry.<br>
It needs <code>curl</code>, which Windows 10+, Mac and nearly every Linux already have. <code>zenity</code> or <code>kdialog</code> gives you file pickers on Linux.<br>
Windows might show a SmartScreen warning because the exe isnt signed, click More info then Run anyway.
</p>

</details>

<details open>
<summary align="center"><b>🎮 Supported Games 🎮</b></summary>

<div align="center">

| Game | Mod loader | Mods come from |
|---|---|---|
| Gorilla Tag | BepInEx | MonkeForge (default) or Thunderstore |
| ULTRAKILL | BepInEx | Thunderstore |
| REPO | BepInEx | Thunderstore |
| White Knuckle | BepInEx | Thunderstore |
| Lethal Company | BepInEx | Thunderstore |
| Valheim | BepInEx | Thunderstore |
| Risk of Rain 2 | BepInEx | Thunderstore |
| PEAK | BepInEx | Thunderstore |
| Content Warning | BepInEx | Thunderstore |
| Muck | BepInEx | Thunderstore |
| Subnautica | BepInEx | Thunderstore |
| BONELAB | MelonLoader | Thunderstore |
| BONEWORKS | MelonLoader 0.5.7 | Thunderstore |
| Geometry Dash | Geode | Geode index |
| WEBFISHING | GDWeave | Thunderstore |
| Brotato | Godot Mod Loader (built in) | Thunderstore |
| Dome Keeper | Godot Mod Loader (built in) | your own .zip files (Thunderstore has none yet) |
| Windowkill | Godot Mod Loader (built in) | your own .zip files |
| Endoparasitic | Godot Mod Loader (built in) | your own .zip files |

</div>

<p align="center">
Other unity games work too, just point it at the exe with Custom game. For other godot games you can pick the loader yourself in Settings.<br>
BONELAB and BONEWORKS means code mods from Thunderstore, not the mod.io levels and avatars.<br>
Geometry Dash, the built in godot ones and BONEWORKS are brand new and i havent tried them in a real install yet, so tell me if somethings broke.
</p>

</details>

<details>
<summary align="center"><b>📸 Screenshots 📸</b></summary>

<p align="center">
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/installed.png?raw=true" width=48%>
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/logs.png?raw=true" width=48%>
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/r2modman.png?raw=true" width=48%>
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/monke.png?raw=true" width=48%>
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/grid.png?raw=true" width=48%>
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/compact.png?raw=true" width=48%>
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/bigpicture.png?raw=true" width=48%>
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/geometrydash.png?raw=true" width=48%>
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/picker.png?raw=true" width=48%>
<img src="https://github.com/sevvy-wevvy/sevs-mod-manager/blob/main/docs/loadouts.png?raw=true" width=48%>
</p>

<p align="center">Installed, Logs, the r2modman, MonkeModManager, Grid, Compact and Big Picture layouts, Geometry Dash, the game picker and Loadouts. You can switch layout and theme in Settings and it changes instantly.</p>

</details>

<details>
<summary align="center"><b>📃 Features 📃</b></summary>

<p align="center">
<b>Mods</b><br>
Browse and download from Thunderstore, MonkeForge and the Geode index<br>
Gorilla Tag uses <a href="https://monkeforge.org">MonkeForge</a> by default, you can switch it to Thunderstore<br>
MonkeForge and Geode downloads are checked against their SHA-256<br>
Search and filter mods (All / Featured / Verified / Unverified)<br>
Warns before installing unverified mods<br>
Auto-installs dependencies and the right mod loader (BepInEx, MelonLoader, GDWeave or Geode)<br>
Install your own .dll, .zip or .geode files, or drag and drop them onto the window<br><br>

<b>Installed</b><br>
Enable, disable, update and delete mods, or update everything in one click<br>
Conflict detection when two mods ship the same file<br><br>

<b>Loadouts, Modpacks and Config</b><br>
Save and swap loadouts, share modpacks as <code>.smmpack</code> files<br>
Edit BepInEx and MelonLoader configs right in the app<br><br>

<b>Logs</b><br>
Live game log, your last 10 sessions, search and filters<br>
"Possible culprit" banner when a mod crashes your game<br><br>

<b>Speed</b><br>
Mod lists and icons are cached on disk so it opens fast and still works when a site is down. Press Refresh to grab a new list.<br><br>

<b>Games</b><br>
Finds your Steam games on every OS, Proton included, and switches between them in one click<br>
On Linux it sets up BepInEx, MelonLoader, GDWeave and Geode for Proton for you (the Steam launch option), or press Configure to Proton in Settings<br>
Shows each games own icon<br>
Six layouts (Sev's Mod Manager, r2modman, MonkeModManager, Grid, Compact and Big Picture) and five themes, all switch live<br>
</p>

</details>

<details>
<summary align="center"><b>🎣 WEBFISHING 🎣</b></summary>

<p align="center">
WEBFISHING is made in godot, not unity, so it uses <a href="https://github.com/NotNite/GDWeave">GDWeave</a> instead of BepInEx. Pick WEBFISHING in the game picker and everything else works the same.<br>
GDWeave gets installed next to <code>webfishing.exe</code> (a <code>GDWeave</code> folder and <code>winmm.dll</code>). Its pinned to 2.0.14, the last version since GDWeave isnt updated anymore, and the download has to match a SHA-256 before anything gets unpacked.<br>
Mods come from the <a href="https://thunderstore.io/c/webfishing/">WEBFISHING Thunderstore</a> and go in <code>GDWeave/mods/&lt;mod id&gt;</code>. It reads the mod id out of each mods own manifest.json, so the weird zip layouts work too.<br>
Disabling a mod renames its manifest.json to manifest.json.disabled, GDWeave skips folders without one.<br>
What got installed is saved in <code>Several Bees/settings/gdweave_mods.json</code> in the game folder. Configs a mod ships in <code>GDWeave/configs</code> are only copied if you dont have that file yet, so updates never reset your settings.<br>
If two mods want the same folder (Lure and LureRefreshed both use <code>Sulayre.Lure</code>) it stops and tells you instead of overwriting one with the other.<br><br>

<b>Linux</b><br>
The game only has a Windows build so it runs through Proton, and needs the launch option <code>WINEDLLOVERRIDES="winmm=n,b" %command%</code>. The app sets it for you like it does for unity games.<br>
From a terminal: <code>smm --launch-option</code> prints it for the game you picked last, <code>smm --set-launch-option</code> writes it into Steam (close Steam first).<br>
If the game opens without mods under Proton, the GDWeave readme has a fix with a <code>bcryptprimitives.dll</code>, and GDWeave needs .NET 8 on Windows.<br><br>

<b>Windows</b><br>
Pick WEBFISHING, install a mod and GDWeave comes with it. Then start the game from Steam or press Play.<br><br>

<b>Mac</b><br>
WEBFISHING has no Mac build, so you need something like CrossOver or Whisky running the Windows Steam. Point the app at <code>webfishing.exe</code> inside that bottle with Custom game and it gets detected as GDWeave. Add <code>winmm</code> as a native,builtin DLL override in the bottle. This hasnt been tested.<br><br>

<b>Modpacks (.smmpack)</b><br>
To use a pack someone sent you, double click the <code>.smmpack</code>, drop it on the window, or go to Modpacks, press Import and pick it, then Apply. That puts GDWeave in and swaps your <code>GDWeave/mods</code> and <code>GDWeave/configs</code> for the ones in the pack.<br>
On Linux you also still need the launch option above. The format is in <a href="docs/smmpack.md">docs/smmpack.md</a>.<br><br>

<b>Safety</b><br>
Thunderstore doesnt give out hashes, so every download has to be exactly the size Thunderstore lists, is capped at 256 MB, and every file in the zip gets its CRC checked.<br>
The whole zip is refused if any path in it is absolute, has a drive letter or goes up with <code>..</code>, and it never writes outside the game folder. Nothing from a mod ever gets run by the manager.
</p>

</details>

<details>
<summary align="center"><b>🛠️ Build It Yourself 🛠️</b></summary>

<p align="center">You only need a C compiler. The whole thing is C99 on <a href="https://github.com/goome-ui/c-goome">goome</a>, no other libraries.</p>

```sh
git clone https://github.com/sevvy-wevvy/sevs-mod-manager
cd sevs-mod-manager
./build.sh
./build/smm
```

<p align="center">
<code>./build.sh test</code> runs the tests, <code>./build.sh win</code> makes the Windows exe with mingw.<br>
<code>SMM_DEMO=1 ./build/smm</code> opens it with fake games and mods and no network, handy for trying it out.
</p>

</details>

<details>
<summary align="center"><b>🛠 Pull Requests 🛠</b></summary>

<p align="center">
Want to help with this project? Make A pull request!<br>
Pull request allow for anyone to request a change to this code. In turn meaning that <b>YOU</b> can contribute to this project.<br>
As long as it works, and doesnt vary off too far from the main idea its very likely it get accepted!
</p>

</details>

<details>
<summary align="center"><b>⚖️ License ⚖️</b></summary>

<p align="center">
This project is licensed under the <b>GPL-3.0</b>.<br>
<sub>
• You can use, change and share it<br>
• If you share a changed version it has to stay GPL-3.0 and open source<br>
• Keep the original credit
</sub><br><br>
In short: play fair, keep it open, and give credit where it's due.
</p>

</details>

<details>
<summary align="center"><b>🩷 Donate 🩷</b></summary>

<p align="center">
Ko-fi (Preferred): <a href="https://sevvy-wevvy.com/kofi">sevvy-wevvy.com/kofi</a><br>
Patreon: <a href="https://sevvy-wevvy.com/patreon">sevvy-wevvy.com/patreon</a><br>
Throne: <a href="https://sevvy-wevvy.com/throne">sevvy-wevvy.com/throne</a>
</p>

</details>

<p align="center">
This is a full rewrite of the old C# app, in C. Discord rich presence didnt make it over, and the old C# code is still in the git history before the rewrite.
</p>

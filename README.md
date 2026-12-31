<p align="center"><b>English</b> &nbsp; · &nbsp; <a href="README_ZH.md">简体中文</a></p>

![prune and zy share a striped umbrella on a window at dusk](media/banner.webp)

<p align="center"><strong>A plum and an octopus live on your Windows desktop.</strong><br>
Move a window with one of them on it. Then try closing it.</p>

<p align="center"><a href="https://github.com/prune-wlion/Prune/releases/latest/download/Prune-Windows-x64.zip"><img src="media/download.svg" alt="Download for Windows x64" width="262" height="46"></a><br>
<a href="https://github.com/prune-wlion/Prune/releases/download/v2.1.4/prune-in-motion.mp4">Download the 54-second film</a> &nbsp; · &nbsp; <a href="https://github.com/prune-wlion/Prune/releases/latest">Release notes</a> &nbsp; · &nbsp; <a href="https://github.com/prune-wlion/Prune/releases/download/v2.1.4/prune-media.zip">Full-size captures</a></p>

## Two ways up a window

**prune** rolls up to a gap, squashes down and springs across. The little green orb is how prune grabs things. **zy** takes the side of the window, one soft tentacle at a time. Try picking zy up and see how long that calm expression lasts.

<table>
<tr>
<td width="50%"><img src="media/crossing.gif" alt="zy climbs a window while prune jumps to the next one"><br><b>Mind the gap</b><br>Move the second window and watch the landing.</td>
<td width="50%"><img src="media/bubbles.gif" alt="zy blows a bubble towards prune"><br><b>Give them a minute</b><br>Leave them side by side. Sometimes zy has an idea.</td>
</tr>
<tr>
<td><img src="media/rhythm.gif" alt="Ripples spread under the two pets on the taskbar"><br><b>Type a few words</b><br>Set them on the taskbar. Watch the edge under zy.</td>
<td><img src="media/clocks.gif" alt="A countdown above prune and a stopwatch above zy"><br><b>Two little clocks</b><br>Right-click prune to count down or zy to count up.</td>
</tr>
<tr>
<td><img src="media/side-nest.gif" alt="The room turns in 3D as leaves tumble from the frame"><br><b>Behind the vine</b><br>Pull the ring at the screen edge. Drag a corner to turn their room.</td>
<td><img src="media/dreams.gif" alt="prune and zy settle together into a pink cushion"><br><b>Room for two</b><br>They pick their own moments to play and to doze off.</td>
</tr>
</table>

<details>
<summary>Six stills from their day</summary>

<table>
<tr><td width="50%"><img src="media/pickup.webp" alt="zy wriggles in the air"></td><td width="50%"><img src="media/catch.webp" alt="The green orb halfway between the two friends"></td></tr>
<tr><td><img src="media/wand.webp" alt="prune holds a star wand next to a tiny zy"></td><td><img src="media/shelter.webp" alt="Sharing an umbrella"></td></tr>
<tr><td><img src="media/window.webp" alt="Inside the nest by day"></td><td><img src="media/night-window.webp" alt="The same room after dark"></td></tr>
</table>

Captured from the Windows app in its test mode. We arranged the wallpaper and test windows and cued the actions for filming. In daily use the pets choose when to play.

</details>

## Getting started

1. Extract the ZIP to a folder you plan to keep and run `Prune.exe`. To upgrade, quit the previous copy first.
2. Right-click either pet and click **EN** at the top right. Both menus and the room switch together. The choice survives a restart.
3. Drag a pet onto a window ledge or into the open room. Drag the room by its frame to either side of the screen to put it away.

<details>
<summary>Language switch in action</summary>

<img src="media/menus.gif" width="640" alt="Switch from Chinese to English on prune, then switch back on zy">

</details>

**Settings** lets you resize each pet separately. **Start at login** is enabled on first launch. If you turn on click-through, right-click the tray icon to enable pet clicks again.

**Privacy.** To find ledges, Prune uses window geometry and samples a few pixels of the active window locally. It doesn't save or upload the image, or log what you type. You can disable **Detect long lines** under **Settings → Exploration → Inside windows**. Some apps expose too little detail for reliable footing.

## Contributing

Found a ledge they keep falling through? [Open an issue](https://github.com/prune-wlion/Prune/issues) with the Windows version, display scale and steps to reproduce. Crop private details out of any screenshots.

To build, install MinGW-w64 (`g++` and `windres`) and the Windows SDK with `fxc.exe`. Run `.\build.ps1` in PowerShell. The executable lands in `dist`. For a pull request, include a small test or a clip showing the change.

Free for noncommercial use under the [PolyForm Noncommercial License 1.0.0](LICENSE).

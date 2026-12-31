<p align="center"><a href="README.md">English</a> &nbsp; · &nbsp; <b>简体中文</b></p>

![黄昏的窗沿上，prune 和 zy 挤在一把蓝白条纹伞下](media/banner.webp)

<p align="center"><strong>在 Windows 桌面养一颗小李子和一只豆豆章鱼。</strong></p>

<p align="center"><a href="https://github.com/prune-wlion/Prune/releases/latest/download/Prune-Windows-x64.zip"><img src="media/download-zh.svg" alt="下载 Windows x64 版" width="262" height="46"></a><br>
<a href="https://github.com/prune-wlion/Prune/releases/download/v2.1.4/prune-in-motion.mp4">下载 54 秒短片</a> &nbsp; · &nbsp; <a href="https://github.com/prune-wlion/Prune/releases/latest">更新记录</a> &nbsp; · &nbsp; <a href="https://github.com/prune-wlion/Prune/releases/download/v2.1.4/prune-media.zip">原图和动图</a></p>

## 认识一下它俩

**prune** 是颗小李子。绕着它转的那颗绿球就是它的手，开门、拿东西都靠它。

**zy** 是只豆豆章鱼。自己倒挂在窗口底下挺自在，你用鼠标把它拎起来，它可就不乐意了。

<table>
<tr>
<td width="50%"><img src="media/crossing.gif" alt="zy 攀上窗沿，prune 跳到另一扇窗"><br>zy 好不容易爬上来，prune 又跳到隔壁去了。</td>
<td width="50%"><img src="media/bubbles.gif" alt="zy 朝 prune 吹了个泡泡"><br>zy 吹了个泡泡，俩小家伙一起仰着头看。</td>
</tr>
<tr>
<td><img src="media/rhythm.gif" alt="任务栏上，波纹从两只脚下荡开"><br>你敲键盘，zy 拍任务栏，prune 跟着一颠一颠的。</td>
<td><img src="media/clocks.gif" alt="prune 头上的倒计时和 zy 头上的正计时"><br>说好只歇五分钟。prune 倒计时，zy 记着你到底歇了多久。</td>
</tr>
<tr>
<td><img src="media/side-nest.gif" alt="转动立体小屋，花叶从边框上落下来"><br>拉一下藤蔓上的圆环，小屋就出来了。捏住屋角还能转。</td>
<td><img src="media/dreams.gif" alt="prune 和 zy 在粉色软垫里依偎着睡着了"><br>明明楼上有床，偏要挤在桌面上睡。</td>
</tr>
</table>

<details>
<summary>翻看它们一天里的六张照片</summary>

<table>
<tr><td width="50%"><img src="media/pickup.webp" alt="被拎起来的 zy 正在挣扎"></td><td width="50%"><img src="media/catch.webp" alt="传到半空中的绿球"></td></tr>
<tr><td><img src="media/wand.webp" alt="prune 拿着星星法杖，zy 变小了"></td><td><img src="media/shelter.webp" alt="一起撑一把伞"></td></tr>
<tr><td><img src="media/window.webp" alt="白天的小屋"></td><td><img src="media/night-window.webp" alt="入夜之后的窗景"></td></tr>
</table>

画面取自 Windows 程序的实机测试模式。拍摄时布置了壁纸和测试窗口，安排了动作出场时间。平时遇到这些小动作要看它们的兴致。

</details>

## 第一次见面

1. 把压缩包解压到固定文件夹，双击 `Prune.exe`。更新前先退出旧版。
2. 右键点任意一只或小屋，点右上角的 **CN / EN**。三个菜单共用语言，重启后也会记住。
3. 可以把它们拖到窗沿，也可以直接拖进小屋。拖住屋框往屏幕左边或右边推，就能把家收起来。

<details>
<summary>看看语言切换效果</summary>

<img src="media/menus.gif" width="640" alt="在 prune 处切到英文，再从 zy 处切回中文">

</details>

**交互与设置** 里可以分别调整两只的大小。首次启动默认开启「开机自启动」。如果打开了鼠标穿透，右键点系统托盘图标，选「恢复鼠标交互」。

**关于隐私**　为了找落脚点，程序会读取窗口边界，在本机采样前台窗口的少量像素。画面不会保存或上传，打字内容也不会记录。可在「交互与设置 → 桌面探索 → 探索窗口内部」关闭「可见长线补识别」。有些应用提供的结构有限，宠物偶尔会踩空。

## 一起改进

如果在同一个地方反复踩空，欢迎[提个问题](https://github.com/prune-wlion/Prune/issues)，写上 Windows 版本、显示缩放比例和复现步骤。附图前记得裁掉私人信息。

编译需要 MinGW-w64 的 `g++`、`windres` 和带 `fxc.exe` 的 Windows SDK。在 PowerShell 中运行 `.\build.ps1`，生成的程序在 `dist` 目录。提交改动时，附上相关测试或一段展示前后差异的短片就好。

本项目依照 [PolyForm Noncommercial License 1.0.0](LICENSE) 许可，免费供非商业用途使用。

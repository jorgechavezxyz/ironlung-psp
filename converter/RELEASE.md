Makes the PSP version of Iron Lung from **your own copy** of the game (the Windows version). No game files are included, and nothing is downloaded while it works.

**Which file?**
- Windows: `IronLungConverter-windows-x64.zip`
- Mac with an Apple chip (M1 or newer): `IronLungConverter-macos-arm64.zip`
- Mac with an Intel chip: `IronLungConverter-macos-x64.zip`

**How to use it**
1. Unpack the zip completely, then open the converter (Windows: `IronLungConverter.exe` in the unpacked folder).
2. The first time, the system warns that the app is not signed. Windows: *More info > Run anyway*. Mac: right-click the app > *Open*; if there is no such button: *System Settings > Privacy & Security > Open Anyway*.
3. Choose the folder that has `Iron Lung.exe` in it, choose your PSP's memory card, press *Convert*. It takes about a minute.
4. On the PSP: Game > Memory Stick > Iron Lung. The PSP needs custom firmware.

Saves on the card are kept when you convert again. Please do not pass on the folder it makes: that is the game itself.

**What has been tested**
- The port has been played on a real PSP-3000. This newer build has passed its checks in the PPSSPP emulator, but has not run on a real PSP yet.
- Both Mac versions have converted the real game (the Intel one on a Mac with an Apple chip), and what they made runs in the emulator. The Windows version passes a self-test without the game; nobody has made a whole conversion with it yet. If something goes wrong, please open an issue with the text from the window.
- The port knows the version of the game made with Unity 2021.1 (2.3). For any other it stops with a message.

An unofficial fan project, not affiliated with or endorsed by the makers of Iron Lung, Unity or Sony.

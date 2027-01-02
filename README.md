# Linux FileCommander

A fast, modern dual-pane file manager for Linux built with **C++17** and **Qt 6**, inspired by classic Norton / Total Commander workflows.

## Key Features
* **Dual-Pane File Management:** Keyboard-driven (`F3`–`F12`, `Tab`, `Backspace`) and Drag & Drop with smart conflict resolution and asynchronous background jobs.
* **8 Languages Built-in:** Deutsch, English, Français, Español, Português, עברית (Hebrew), 简体中文 (Mandarin), 日本語 (Japanese).
* **3 Visual Themes:** Light, Dark Mode, and Classic Blue.
* **Integrated Media & Tools:**
  * **Image Viewer & Slideshow:** HiDPI-sharp rendering, fullscreen overlay (`F11`), zoom, rotation, and customizable slideshow interval.
  * **Video Viewer:** Qt Multimedia playback with fullscreen (`F11`) and lossless/FFmpeg rotation.
  * **Batch Image Converter:** Convert folders of images between PNG, JPG, BMP, WebP, and TIFF with live preview tracking.
  * **Duplicate Finder:** Multi-threaded SHA-256 duplicate scanner with one-click cleanup.
  * **Network Drives & SFTP:** Connect to SMB/CIFS, SFTP, and FTP shares via `gio mount`.
  * **Address Book & Shutdown Timer:** Built-in SQLite contact manager and scheduled power actions.
  * **Integrated Terminal (`F12`):** Quick command execution directly inside the active directory.

## Installation (Debian / Ubuntu / Linux Mint)
Download the latest `.deb` package from the [Releases](../../releases) page and install it:
```bash
sudo apt install ./linux-filecommander-*.deb
```

## Build from Source
### Dependencies (Ubuntu / Linux Mint)
```bash
sudo apt update
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-multimedia-dev qt6-tools-dev libsqlite3-dev ffmpeg libqt6svg6-dev
```

### Compile & Run
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j\$(nproc)
./build/LinuxFileCommander
```

<p align="center">
  <img src="logo.png" alt="Infinity Logo" width="110" />
</p>

<h1 align="center">Infinity</h1>

<p align="center">
  <strong>Fast, zero-cloud, cross-platform local network file sharing built in native C++23.</strong><br/>
  Share files, photos, and multi-file batches directly between Windows, macOS, Linux, Android, and iOS over LAN.<br/>
  Powered by <a href="https://github.com/sudarshan0sharma/Pixel0">Pixel0</a>.
</p>

---

## Overview

**Infinity** is a native cross-platform LAN file sharing application built from a single C++23 codebase. It requires no internet connection, no accounts, and no cloud intermediary. Devices discover each other automatically on the same Wi-Fi or Ethernet network and stream files directly over parallel TCP connections.

## Key Features

- **Cross-Platform Native Binaries**: Runs natively on Windows (Vulkan), macOS (Metal), Linux (Vulkan), Android (Vulkan), and iOS (Metal) from one shared C++ codebase.
- **Parallel Multi-Stream Transfers**: Splits multi-file batches across 1 to 4 concurrent TCP streams with 128 KB low-memory chunking, atomic `.part` writes, and zero-hang socket timeouts.
- **Automatic Multi-NIC LAN Discovery**: Built-in UDP multicast (`224.0.0.251:53318`), per-interface directed subnet broadcast, and direct unicast query replies work reliably across multi-adapter Windows machines, macOS, iOS, and Android. Includes Direct IP connect as a fallback.
- **Group Sharing Mode**: Create a LAN group lobby, approve join requests, and broadcast files from any member to every other device in the room at once, with real-time member join/leave synchronization.
- **Native OS Share Sheet & Drag-and-Drop**:
  - **Windows 11**: Native Share Sheet (`windows.shareTarget`), Explorer **Send to > Infinity**, and window drag-and-drop.
  - **macOS**: Native Finder/Photos **Share Extension** (`InfinityShareExtension.appex`), **Open With**, Dock drop, window drag-and-drop, and top menu bar tray (`NSStatusItem`).
  - **iOS**: Native Share Sheet (`CFBundleDocumentTypes`), **Photos & Videos** (`PHPickerViewController`) vs **Browse Files** action sheet, one-tap **Open in Files App** (`shareddocuments://`), and native **QuickLook** preview.
  - **Android**: Native `ACTION_SEND` / `ACTION_SEND_MULTIPLE` Share Sheet, multi-file document picker, folder picker, and transfer notifications.
- **Device Trust & Always Allow**: Each device generates a persistent UUID v4 stored in OS secure storage. Mark trusted devices as **Always Allow** in the Devices tab for instant zero-prompt transfers.
- **Background Tray & Graceful Shutdown**: Optional **Minimize to System Tray / Menu Bar on Close** toggle on desktop, plus clean socket, transfer, group, and mDNS teardown on exit.

---

## Desktop Showcase (Windows / macOS / Linux)

<p align="center">
  <img src="screenshots/desktop_receive.jpg" alt="Infinity Receive Screen" width="100%" /><br/>
  <sub><b>Receive &amp; LAN Presence</b>: Animated radar avatar, one-tap IP:port copy pill, online status badge, and quick save folder switcher.</sub>
</p>

<div align="center">
  <table>
    <tr>
      <td align="center" width="50%">
        <img src="screenshots/desktop_send.jpg" alt="Infinity Send Screen" width="100%" /><br/>
        <b>Nearby Discovery &amp; Direct IP</b><br/>
        <sub>Automatic multi-NIC mDNS discovery of nearby devices alongside a compact Direct IP Connect fallback bar.</sub>
      </td>
      <td align="center" width="50%">
        <img src="screenshots/desktop_incoming_request.jpg" alt="Incoming Transfer Request" width="100%" /><br/>
        <b>Incoming Transfer Prompt</b><br/>
        <sub>Clean accept/decline confirmation dialog with sender device info, file count, and total size.</sub>
      </td>
    </tr>
    <tr>
      <td align="center" width="50%">
        <img src="screenshots/desktop_transfer_complete.jpg" alt="Transfer Completed View" width="100%" /><br/>
        <b>Live Transfer Progress &amp; Actions</b><br/>
        <sub>Real-time progress tracking with one-click Open and Show in Folder actions upon completion.</sub>
      </td>
      <td align="center" width="50%">
        <img src="screenshots/desktop_group_lobby.jpg" alt="Group Sharing Lobby" width="100%" /><br/>
        <b>Group Sharing Lobby</b><br/>
        <sub>Create a LAN group room, manage live members with Host indicators, and launch multi-device broadcast transfers.</sub>
      </td>
    </tr>
    <tr>
      <td align="center" width="50%">
        <img src="screenshots/desktop_devices.jpg" alt="Devices and Permissions" width="100%" /><br/>
        <b>Devices &amp; Always Allow</b><br/>
        <sub>Persistent UUID v4 device identity with per-device Always Allow auto-accept toggles for trusted hardware.</sub>
      </td>
      <td align="center" width="50%">
        <img src="screenshots/desktop_history.jpg" alt="Transfer History" width="100%" /><br/>
        <b>Transfer History</b><br/>
        <sub>Filterable All, Sent, and Received log with status badges and instant file-location reveal.</sub>
      </td>
    </tr>
    <tr>
      <td align="center" width="50%">
        <img src="screenshots/desktop_settings.jpg" alt="Settings Screen" width="100%" /><br/>
        <b>Profile, Accent &amp; Save Location</b><br/>
        <sub>Customizable discoverable name, dynamic accent color swatches, and default save folder management.</sub>
      </td>
      <td align="center" width="50%">
        <img src="screenshots/desktop_windows_share_sheet.jpg" alt="Windows 11 Share Sheet" width="100%" /><br/>
        <b>Native Windows 11 Share Sheet</b><br/>
        <sub>Registered as a native OS Share Target so you can share files straight into Infinity from Explorer or any app.</sub>
      </td>
    </tr>
  </table>
</div>

<p align="center">
  <img src="screenshots/desktop_windows_sendto.jpg" alt="Windows Explorer Send To Menu" width="75%" /><br/>
  <sub><b>Explorer Send To Integration</b>: Right-click any file or batch in Windows File Explorer and send directly to Infinity.</sub>
</p>

---

## Downloads

Pre-built binaries for Windows, macOS, iOS, and Android (split-per-ABI) are available on the [Releases](https://github.com/sudarshan0sharma/Infinity/releases) page.

## Building

Infinity uses the **Pixel0** SDK and CLI. Clone [Pixel0](https://github.com/sudarshan0sharma/Pixel0) and place this repository under `examples/infinity` (or pass `-DPIXELZERO_SDK_ROOT=<path>`).

### Android (Split-per-ABI Release APKs)
```bash
pixel0 build apk --release --split-per-abi
```

### Windows (x86_64 Vulkan)
```bash
pixel0 build windows --release
```

### macOS (arm64 Metal + Share Extension)
```bash
bash scripts/build_macos.sh
```

### iOS (arm64 Metal Physical Device)
```bash
bash scripts/build_ios_device.sh
```

### Linux (Vulkan)
```bash
pixel0 build linux --release
```

## Architecture

```text
Infinity/
├── src/
│   ├── main.cpp                   # App entry, responsive nav shell, Share/Drop hook, desktop window & tray config
│   ├── net/
│   │   ├── infinity_proto.*       # Framed TCP control/data protocol, RAII UniqueSocket, AtomicPartFile
│   │   └── transfer_engine.*      # Parallel sender/receiver streams, Group lobby & fan-out, mDNS coordination
│   ├── state/
│   │   └── infinity_store.*       # Persistent UUID, profile, trusted devices, history, staged files
│   └── screens/                   # Onboarding, Receive, Send, Transfer, Group, Devices, History, Settings
├── android/                       # AndroidManifest (Share Sheet + Vulkan) and Java file/folder/notification bridges
├── ios/                           # Info.plist (Local Network, Bonjour, Files app, Document Types) & AppIcon
├── macos/                         # Native macOS Share Extension (InfinityShareExtension.mm)
├── windows/                       # Win32 icon resource (app.rc) & Windows 11 Share Target (AppxManifest.xml)
└── scripts/                       # macOS and iOS arm64 bundling scripts
```

## Powered by Pixel0

Infinity is built entirely with **[Pixel0](https://github.com/sudarshan0sharma/Pixel0)**, an experimental declarative C++23 cross-platform UI framework with hardware-accelerated Vulkan and Metal rendering, zero-overhead native OS bridges, and tiny standalone binaries (~2.3 MB on macOS/iOS, ~6.7 MB on Windows/Android).

- **Framework Repository**: [sudarshan0sharma/Pixel0](https://github.com/sudarshan0sharma/Pixel0)
- **Companion Tech Demo**: [sudarshan0sharma/Pixel0Music](https://github.com/sudarshan0sharma/Pixel0Music)

## License

MIT License. See [LICENSE](LICENSE) for details.

### Desktop transfer tests

Use an existing Pixel0 checkout and a separate build directory. These tests use
temporary files and the engine test briefly advertises a LAN receiver. Run on a
trusted test network. Its test callback accepts only the loopback test sender.

```sh
cmake -S . -B build-infinity-tests -DPIXELZERO_SDK_ROOT=/path/to/Pixel0 \
  -DINFINITY_BUILD_TESTS=ON -DPIXELZERO_ENABLE_DESKTOP_GLFW=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-infinity-tests --target test_receive test_transfer_engine
ctest --test-dir build-infinity-tests --output-on-failure
```

The tests cover independent partial files, name collisions, empty files, parallel
TCP streams, mismatched metadata, interrupted sends, simultaneous offers,
declines, cancellation and shutdown with a silent client.

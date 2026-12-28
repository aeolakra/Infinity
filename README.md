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

# 🗺️ Project Context & Codebase Map
> Fork ของ LewisOrton/tailremote (`origin` = tanarit93/tailremote, `upstream` = LewisOrton) ใช้แทน Chrome Remote Desktop บนเครื่อง DESKTOP-84KGJOD

---

## 1. 🌐 ภาพรวมระบบ & สถาปัตยกรรม

- **คืออะไร:** remote desktop ผ่าน Tailscale host เป็น Win32 native, viewer เป็นหน้าเว็บใน browser ไม่มี server กลาง
- **Tech Stack:** C++ (Win32, D3D11, DXGI, Media Foundation), C11 (`tailrtc/` WebRTC stack เขียนเอง), JavaScript ล้วน (`web/`), CMake, Swift (`macos/` ไม่ได้แตะใน fork นี้)
- **License:** AGPL-3.0 upstream ปิด PR ภายนอกอัตโนมัติ (`close-prs.yml`) งานแก้อยู่ใน fork เท่านั้น
- **High-Level Flow:**
  browser ของ viewer ➔ `https://<host>.ts.net:7443` (`tailscale serve`) ➔ `127.0.0.1:17581` (HTTP server ใน host) ➔ ตรวจ peer + allowlist ➔ `/api/offer` เปิด WebRTC session ➔ capture thread (DXGI/WGC/GDI) ➔ encoder (H264) ➔ RTP ไป viewer; input กลับมาทาง data channel ➔ `Input.cpp`
- **โหมดรัน:** service `TailRemote` (LocalSystem) เปิด `TailRemote.exe --host` เป็น SYSTEM ใน session ผู้ใช้ จึงคุมหน้าต่าง elevated, UAC, lock screen ได้ มี process สิทธิ์ user อีกตัวเป็น tray/panel

---

## 2. 📁 โครงสร้างโฟลเดอร์หลัก

- `windows/host/`: host ทั้งหมด (HTTP, auth, capture, encode, input, clipboard, service, updater)
- `windows/tests/`: unit test ของ logic ล้วน (policy, parser) ลงทะเบียนใน `windows/CMakeLists.txt`
- `windows/installer/`, `windows/Packaging/`, `windows/panel/`: ตัวติดตั้งและ UI ฝั่ง Windows
- `web/`: viewer (`session.js` การเชื่อมต่อ, `input*.js`, `mobile-ui.js`, `transfer.js` clipboard/ไฟล์)
- `tailrtc/`: WebRTC stack (ICE, DTLS, SRTP)
- `.github/workflows/build-windows.yml`: workflow `Build Windows (Unsigned)` ทางเดียวที่ใช้ build

---

## 3. 🧩 แผนที่ฟีเจอร์หลัก

### • Auth และ allowlist ของ viewer
- **หน้าที่:** รับเฉพาะ peer ใน tailnet, ตรวจว่า loopback peer คือ `tailscaled.exe`, ตรวจ Origin บน non-GET, บล็อก Funnel แล้วกรองด้วย `allowedPeers`
- **Entrypoint:** `windows/host/Host.cpp` (`serve()`, pre-routing handler)
- **Core Logic:** `windows/host/PeerAllowlist.h` (`allows`), `windows/host/Tailnet.cpp`
- **Config:** `allowedPeers` ใน `settings.json` อ่านครั้งเดียวตอน host เริ่ม

### • Screen capture
- **หน้าที่:** จับภาพจอ, แปลงเป็น NV12, สลับวิธีจับตาม desktop ที่ active
- **Entrypoint:** `windows/host/RtcMedia.cpp` (worker thread ของ `VideoPipeline`)
- **Core Logic:** `windows/host/Desktop.cpp` (`captureFrame`, `captureSecureGdi`), `CapturePolicy.h`, `DesktopSync.h` (`SetThreadDesktop`), `GraphicsCapture.h` (WGC), `WgcTrayBridge.cpp`
- **ลำดับ:** desktop ปกติ = WGC bridge ➔ WGC in-process ➔ DXGI duplication; secure desktop (UAC, lock screen) = DXGI duplication ➔ GDI BitBlt หลัง grace 2 วินาที

### • Session และ stats
- **Entrypoint:** `windows/host/HostSessionRoutes.cpp` (`/api/offer`, `/api/sessions/{id}/...`)
- **Core Logic:** `windows/host/Session.cpp`, `HostRoutes.cpp` (`/api/status`)

### • Clipboard และไฟล์
- **Entrypoint:** `/api/clipboard`, `/api/files/*` ใน `HostSessionRoutes.cpp`
- **Core Logic:** `windows/host/Transfer.cpp`, `web/transfer.js`

### • Remote Unlock (service)
- **Core Logic:** `windows/host/Service.cpp`

### • Updater (ปิดใน fork)
- **Core Logic:** `windows/host/Updater.h` (`kManifestUrl = L""`), `Updater.cpp`, `UpdaterApply.cpp`

### • Viewer บนมือถือ
- **Core Logic:** `web/mobile-ui.js` (ปุ่ม Keys เปิด soft keyboard), `web/input-touch.js`

---

## 4. 🎯 สารบัญพุ่งเป้าแก้ปัญหา

| อาการ | สาเหตุที่เป็นไปได้ | ไฟล์/ฟังก์ชัน |
| :--- | :--- | :--- |
| viewer ได้ `{"error":"Private same-origin connection required"}` | peer ไม่อยู่ใน `allowedPeers`, หรือ allowlist อ่านผิด | `Host.cpp` (`serve()`), `PeerAllowlist.h` |
| ภาพค้างตอน UAC หรือ lock screen ต้อง reconnect | capture thread ย้ายไป secure desktop ไม่ได้ ดู `lastSessionError` ใน `/api/status` | `DesktopSync.h`, `Desktop.cpp` (`tryEnableSecureGdiFallback`) |
| คุมหน้าต่างบางบานไม่ได้ (Task Manager) | host รันสิทธิ์ user ติด UIPI ต้องรันผ่าน service | `Service.cpp` |
| cursor หายบน viewer หลังออกเกม | `cursorEmbedded_` ค้าง | `Desktop.cpp` (`captureFrame`), `web/session.js` |
| `Windows clipboard is busy.` | เปิด clipboard ไม่ได้ (retry 6×10ms) หรือ browser ยังไม่ allow clipboard | `Transfer.cpp`, `web/transfer.js` |
| host กิน CPU สูง / encoder เป็น `h264_mf_software` | hardware encoder เปิดไม่ได้หรือล้มกลางทางแล้วถูกขึ้นบัญชี `failed` | `EncoderSelection.cpp` (`selectEncoder`), `Encoder.cpp`, `RtcMedia.cpp` |
| มือถือแตะช่องข้อความแล้ว keyboard ไม่ขึ้น | ตามออกแบบ ต้องกดปุ่ม Keys | `web/mobile-ui.js` |
| เข้า URL ไม่ได้จากเครื่อง viewer | เครื่องนั้นปิด Tailscale DNS (MagicDNS) | ไม่ใช่โค้ด |

---

## 5. 🗄️ จุดเก็บข้อมูล, Config & คำสั่งเทสด่วน

- **Settings:** `C:\ProgramData\TailRemote\settings.json` (Authenticated Users เขียนได้ service host กับ user host ใช้ไฟล์เดียวกัน)
  - `allowedPeers`: array ของชื่อเครื่อง จับคู่ชื่อเต็มหรือ label แรกของ MagicDNS ไม่สนตัวพิมพ์ ไม่มี key = รับทุก peer, array ว่าง = ไม่รับใคร แก้แล้วต้อง restart service
- **ติดตั้ง:** `C:\Program Files\TailRemote`, service `TailRemote` (Auto, LocalSystem)
- **พอร์ต:** `127.0.0.1:17581` (host), `tcp:7443` (`tailscale serve`), `7444` (Direct/LAN mode เป็น HTTP ไม่เข้ารหัส ไม่ใช้)
- **ไม่มี log file:** ดูสถานะจาก `curl http://127.0.0.1:17581/api/status` (`sessions[].capture`, `framesEncoded`, `lastSessionError`) stats ราย session อ่านได้เฉพาะเจ้าของ session
- **Build:** เครื่องนี้ไม่มี cmake/VS Build Tools push ขึ้น `main` ของ fork แล้วรอ workflow
  - `gh run list --repo tanarit93/tailremote --limit 1`
  - `gh run download <id> --repo tanarit93/tailremote --dir ../tailremote-build/pkgN`
- **ติดตั้ง build ใหม่ (ต้องกด UAC เอง):** `Start-Process <setup.exe> -ArgumentList '/VERYSILENT','--remote-unlock' -Verb RunAs`
- **ทดสอบ secure desktop:** เปิด UAC ด้วย `Start-Process cmd -Verb RunAs` ขณะมี viewer เชื่อมต่อ แล้ว poll `/api/status` capture ต้องไม่เป็น `none` และ `framesEncoded` ต้องเพิ่มต่อ

---

## 6. ⚠️ หลุมพรางและกฎเหล็ก

- **Known Gotchas:**
  - *หน้าต่างบน capture thread:* `SetThreadDesktop` ล้มด้วย `ERROR_BUSY` (0x800700aa) ถ้า thread มีหน้าต่าง WGC in-process ทิ้งหน้าต่าง `UserAdapterWindowClass` ไว้บน thread ที่สร้าง session จึงต้องสร้างบน thread ของ `GraphicsCapture` เอง (`3e9ccb9`) ห้ามเรียก API ที่สร้างหน้าต่างบน capture thread
  - *JsonVal ชี้เข้า JsonDoc:* `settings::read()["key"]` บน temporary เป็น use-after-free ต้องเก็บ document ไว้ในตัวแปรก่อน (`fd21055`)
  - *CRLF:* working copy เป็น CRLF สคริปต์ที่แก้ไฟล์ด้วย string match ต้องใช้ `\r\n`
  - *Windows 10:* WGC borderless ใช้ไม่ได้ เครื่องนี้ตกไป DXGI duplication เสมอ
  - *Encoder:* `h264_mf` = hardware (Intel Quick Sync), `h264_mf_software` = CPU ถ้าเจอ software ให้ดู `lastSessionError` และรัน `tailremote-probe.exe --all-gpus` (artifact `windows-x64-diagnostic-probe`) ถ้า probe ขึ้น `No Media Foundation encoder available` แปลว่า driver ไม่ได้ลงทะเบียน encoder ต้องลง driver Intel ใหม่จากตัวติดตั้งเต็ม
  - *Intel Quick Sync กับ bitrate:* MFT ของ Intel ค้างหรือคืน `MF_E_NOTACCEPTING` (0xC00D36B5) หลังเปลี่ยน bitrate ผ่าน CodecAPI กลาง stream ห้ามเรียก `applyBitrate` หลังเริ่ม stream กับ encoder นี้ ให้เปิด encoder ใหม่แทน (`6e52290`, `shouldReopenEncoderForBitrate`) ทดสอบซ้ำด้วย `tailremote-probe.exe --stress [scenario]`
  - *Hardware MFT เป็น async:* การรอ event ต้องมี deadline (`nextEvent` ใน `Encoder.cpp`) ไม่งั้น capture thread ค้างเงียบ
  - *watchdog `87d55e9`:* สร้าง duplication ใหม่เมื่อเงียบ 2 วินาทีบน secure desktop ไม่ใช่ตัวแก้อาการภาพค้าง ยังไม่เคยเห็นว่ามันทำงานจริง
- **Critical Invariants:**
  - self IP และ loopback ผ่าน allowlist เสมอ ห้ามตัดการตรวจ peer, Origin, Funnel
  - GDI fallback ทำงานได้เฉพาะเมื่อยืนยันแล้วว่า thread อยู่บน secure desktop (`shouldActivateSecureGdiFallback`)
  - updater ต้องปิดไว้ (`kManifestUrl` ว่าง) ถ้าเปิด host ที่รันเป็น SYSTEM จะดึง binary ของ upstream มาทับ
  - อัปเดตจาก upstream = merge `upstream/main` เข้า fork แล้ว build เอง ไม่มี auto-update
  - commit message ภาษาอังกฤษ Conventional Commits ไม่มี AI trailer

## 📝 Custom Notes & Workflows

- ยังไม่ได้ทดสอบ allowlist จาก `rmx1921` (ต้อง 403) และ `realme-gt-6` (ต้องเข้าได้)
- Tailnet policy ยังเป็น default allow-all การจำกัดอยู่ที่ allowlist ในแอปอย่างเดียว
- loopback API (`127.0.0.1:17581`) เรียกได้จากทุก process บนเครื่อง

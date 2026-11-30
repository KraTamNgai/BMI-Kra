# เว็บไซต์คำนวณดัชนีมวลกาย (BMI) ด้วยภาษา C++ และ HTML

โปรเจกต์นี้รองรับการทำงานได้ทั้ง **2 รูปแบบ** โดยใช้โค้ดคำนวณชุดเดียวกันใน [`src/bmi_core.hpp`](src/bmi_core.hpp):

1. **เปิดบน GitHub Pages ฟรี 24 ชม. (C++ WebAssembly + Single-File HTML)**
   - GitHub Actions (`.github/workflows/deploy-pages.yml`) จะคอมไพล์ [`src/bmi_wasm.cpp`](src/bmi_wasm.cpp) ด้วย Emscripten เป็นไฟล์ WebAssembly (`bmi_core.wasm`) แล้วเปิดใช้งานร่วมกับไฟล์เดียว [`public/index.html`](public/index.html) (รวม HTML, CSS และ JavaScript ไว้ในไฟล์เดียว)
2. **รัน C++ HTTP Web Server โดยตรง (Windows / Linux / GitHub Codespaces / Docker)**
   - [`src/main.cpp`](src/main.cpp) เป็นเว็บเซิร์ฟเวอร์ C++17 (WinSock2 บน Windows / POSIX Socket บน Linux)
3. **เปิดใช้งานไฟล์เดียวแบบออฟไลน์**
   - เปิด [`public/index.html`](public/index.html) ด้วยเบราว์เซอร์ได้ทันทีโดยไม่ต้องรันเซิร์ฟเวอร์ (มีระบบคำนวณสำรองด้วย JavaScript ในตัว)

---

## วิธีเปิดเว็บบน GitHub Pages (ให้คนอื่นเข้าดูได้ตลอด 24 ชม.)

1. สร้าง Repository ใหม่บน GitHub (แบบ **Public**)
2. อัปโหลดไฟล์ทั้งหมดในโฟลเดอร์นี้ขึ้น Repository (รวมโฟลเดอร์ `.github/workflows/`)
   > **สำคัญ:** หากอัปโหลดผ่านหน้าเว็บ GitHub (Upload files) ให้ตรวจสอบว่าไฟล์ `.github/workflows/deploy-pages.yml` ถูกอัปโหลดขึ้นไปด้วย
3. ไปที่แท็บ **Settings** > **Pages** ของ Repository
4. ตรงหัวข้อ **Build and deployment > Source** ให้เลือกเป็น **GitHub Actions**
5. รอประมาณ 1–2 นาทีในแท็บ **Actions** เมื่อขึ้นสีเขียวจะได้ลิงก์ `https://<ชื่อผู้ใช้>.github.io/<ชื่อ-repo>/` สำหรับส่งให้คนอื่นเข้าดูได้ทันที

---

## วิธีรัน C++ Server บน GitHub Codespaces (ทางเลือก)

1. ในหน้า Repository บน GitHub กดปุ่ม **Code** > **Codespaces** > **Create codespace on main**
2. รันคำสั่งใน Terminal:
   ```bash
   ./bmi_server 8080
   ```
3. ในแท็บ **Ports** คลิกขวาที่พอร์ต `8080` > **Port Visibility** > **Public** แล้วนำลิงก์ที่ได้ไปเปิดใช้งาน

---

## วิธีรันบนเครื่อง Windows (Local)

```bash
g++ -std=c++17 -O2 -Wall -Wextra src/main.cpp -o bmi_server.exe -lws2_32
./bmi_server.exe 8080
```
หรือดับเบิลคลิกไฟล์ `start_server.bat` แล้วเปิด http://localhost:8080

## Windows and Linux distributions

Run the helper for each platform from the same source checkout. Both helpers build and run CTest before staging binaries; `dist/` is deliberately ignored by Git.

**Windows (PowerShell):**

```powershell
.\scripts\package-windows.ps1 -QtPrefix C:\Qt\6.12.0\mingw_64
.\dist\windows\bin\BookCatalog.exe
```

Qt Creator/MinGW, CMake and Ninja must be installed. If the compiler is outside the Qt installation, pass its directory with `-MinGw`. The Windows package includes Qt DLLs and the platform and SQLite plugins via `windeployqt`.

**Ubuntu / WSL:** install `build-essential cmake ninja-build qt6-base-dev qt6-qpa-plugins libqt6sql6-sqlite` if absent, then:

```bash
sh scripts/package-linux.sh
./dist/linux/bin/BookCatalog
```

The Linux package uses system Qt libraries and the system SQLite plugin. It is not a self-contained archive. To use a build directory on the Linux filesystem rather than the mounted Windows disk, set `BOOKCATALOG_LINUX_BUILD_DIR` when calling the packaging script.

**Memory verification (Linux / GCC):**

```bash
sh scripts/check-asan-linux.sh
```

The check builds separately with AddressSanitizer and runs the existing CTest suite with leak detection enabled. It covers the test scenarios, not every possible interactive operation.
# Equipment Management & Sales (C++ / Qt 6)

A Windows desktop GUI for managing equipment inventory and recording sales.

## Features
- Dashboard: equipment count, stock units, inventory value, and sales revenue.
- Equipment catalogue: add, edit, delete, and search by ID, name, or category.
- Sales: select an in-stock item, enter quantity, calculate the total, and complete a sale.
- Sales history: view saved transactions.
- SQLite database stored locally in the user's application-data folder.
- Sales use a database transaction so stock deduction and sale recording succeed or fail together.
- Equipment with existing sales cannot be deleted, preserving transaction history.

## Requirements
- Windows 10/11
- Qt 6 (with Widgets and SQLite driver)
- CMake 3.16+
- C++17 compiler (MSVC or MinGW)

## Build with Qt Creator
1. Install Qt 6 with the compiler kit you intend to use, plus CMake.
2. Open `CMakeLists.txt` in Qt Creator.
3. Select a matching Desktop kit (for example, MinGW 64-bit or MSVC 64-bit).
4. Configure and build.
5. Run `EquipmentManagement`.

## Build from a Developer Command Prompt
Make sure `CMAKE_PREFIX_PATH` points to your Qt installation.

```bat
cmake -S . -B build -DCMAKE_PREFIX_PATH=C:\Qt\6.x.x\mingw_64
cmake --build build --config Release
```

For MSVC, use the matching Qt MSVC directory instead of `mingw_64`.

## Database
The app creates `equipment_manager.sqlite` in the operating system's application-data directory. It does not store data beside the executable. Back up that database file to back up your records.

## Notes
- Currency is displayed as MAD; values are entered as numeric amounts.
- This is a local, single-computer application. It does not include user accounts, network synchronization, invoices, tax/VAT rules, barcode scanning, or customer management.


## Build a Windows `.exe` using GitHub Actions (no local Qt installation)

1. Create a new **public or private** repository on GitHub.
2. Upload the contents of this project folder to the repository root. Make sure the `.github/workflows/build-windows.yml` file is included.
3. Open the repository's **Actions** tab.
4. Select **Build Windows EXE** and click **Run workflow** (or push to the `main` branch).
5. Wait for the workflow to finish successfully.
6. Open the completed workflow run and download the artifact named `EquipmentManagement-Windows-x64`.
7. Extract the downloaded ZIP and run `EquipmentManagement.exe`.

The artifact includes the Qt runtime files required to run the application. It is a Windows x64 build. GitHub Actions requires you to sign in to your GitHub account; no repository access is granted to ChatGPT by this process.

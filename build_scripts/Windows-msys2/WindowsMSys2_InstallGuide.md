## Compilation on Windows

The preferred build method on Windows is by using MSYS2 which is a collection
of packages providing unix-like tools to build native Windows software.

Requirements: about 12 GB of free space

The resulting binary is a 64-bit build of Retroshare.

This guide uses the UCRT64 environment of MSYS2. The MINGW64 environment used by
older versions of this guide is [deprecated by MSYS2](https://www.msys2.org/news/#2026-10-24-mingw64-deprecation-update)
and its packages are being removed step by step. If you already have a MINGW64
setup, see [Switching from MINGW64 to UCRT64](#switching-from-mingw64-to-ucrt64).

**If you want to make complete solution without debugging it, prefer to use \build_scripts\Windows-msys2\build.bat**

This batch will install and build all for you. It still uses MINGW64 by default, to build with UCRT64 run these instead:

	build_scripts\Windows-msys2\build\build.bat ucrt64 release autologin "CONFIG+=rs_use_native_dialogs"
	build_scripts\Windows-msys2\build\pack.bat ucrt64 release autologin "CONFIG+=rs_use_native_dialogs"

You only have to clone this repository (with [git for windows](https://gitforwindows.org/)) to a local folder, then start it in a terminal.

At the end, you'll get at ..\\*-msys2\deploy\ the Portable 7zip file.

### MSYS2 INSTALLATION (for editing or debugging)

Download MSYS2 from [MSYS2](https://www.msys2.org/). Installing
MSYS2 requires 64 bit Windows 10 (version 1809) or newer.

Run the installer and install MSYS2.

At the end of the installation, it'll automatically open a UCRT64 shell terminal.
Close it and open MSYS2 MSYS from the start menu. This is the shell you'll
use to install packages with pacman and do maintenance but NOT to build
RetroShare.

First, update your MSYS2 environment to the latest version by typing:

	pacman -Syu

Close the terminal window.

Run MSYS2 MSYS again and finish updating with:

	pacman -Su

Install the default programs needed to build:

	pacman -S base-devel git wget p7zip gcc perl ruby doxygen cmake

Install the 64-bit UCRT toolchain:

	pacman -S mingw-w64-ucrt-x86_64-toolchain

Install all needed dependencies:

	pacman -S mingw-w64-ucrt-x86_64-miniupnpc
	pacman -S mingw-w64-ucrt-x86_64-libxslt
	pacman -S mingw-w64-ucrt-x86_64-xapian-core
	pacman -S mingw-w64-ucrt-x86_64-sqlcipher
	pacman -S mingw-w64-ucrt-x86_64-qt5-base
	pacman -S mingw-w64-ucrt-x86_64-qt5-multimedia
	pacman -S mingw-w64-ucrt-x86_64-ccmake
	pacman -S mingw-w64-ucrt-x86_64-rapidjson
	pacman -S mingw-w64-ucrt-x86_64-json-c
	pacman -S mingw-w64-ucrt-x86_64-libbotan
	pacman -S mingw-w64-ucrt-x86_64-asio

If you want to use QtCreator as IDE, prefer using this one publish by MSYS2 as all build Kit are already setted.

	pacman -S mingw-w64-ucrt-x86_64-qt-creator

*You can start it from the MSYS2 UCRT64 terminal.*


We're done installing MSYS2, close the shell terminal.

### BUILDING RETROSHARE

Now run the MSYS2 UCRT64 shell terminal (it's in the start menu).
We will use it to checkout Retroshare and build it:

	git clone https://github.com/RetroShare/RetroShare.git

Go to the RetroShare directory and get the submodules:

	cd RetroShare
	git submodule update --init --remote libbitdht/ libretroshare/ openpgpsdk/

Configure to your liking, for example:

	qmake-qt5 -r -Wall -spec win32-g++ "CONFIG+=debug" "CONFIG+=rs_autologin"

Now we're ready to build Retroshare. Use the '-j' option with the number of
cores you have for a faster build, for instance if you have 4 cores:

	mingw32-make -j4

Make sure your current Retroshare is not running. Then just run:

	retroshare-gui/src/debug/retroshare.exe

You'll get debug output in the terminal and a running Retroshare instance.

### SWITCHING FROM MINGW64 TO UCRT64

You can keep your existing MSYS2 installation, both environments can be installed
side by side:

1. Update MSYS2 and install the `mingw-w64-ucrt-x86_64-*` packages listed above.
   MSYS2 also links a [migration script](https://gist.github.com/lazka/87606c36f40c6d69ccf40c50c903c963)
   which replaces all installed MINGW64 packages with their UCRT64 versions.
2. Use the MSYS2 UCRT64 terminal instead of MSYS2 MinGW 64-bit.
3. Change `mingw64` to `ucrt64` in your own scripts, IDE settings and PATH,
   for example `C:\msys64\mingw64\bin` to `C:\msys64\ucrt64\bin`.
4. Build in a fresh clone or an empty build directory. Don't reuse files compiled
   with MINGW64, the two environments use different C runtimes and can't be mixed.

UCRT64 installs OpenSSL 4. If compiling fails in `sslfns.cc` or `authssl.cc`, your
libretroshare is too old, update it to a version from October 2026 or newer.

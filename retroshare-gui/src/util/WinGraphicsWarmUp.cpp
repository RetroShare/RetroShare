/*******************************************************************************
 * util/WinGraphicsWarmUp.cpp                                                  *
 *                                                                             *
 * Copyright (c) 2026 Retroshare Team  <retroshare.project@gmail.com>          *
 *                                                                             *
 * This program is free software: you can redistribute it and/or modify        *
 * it under the terms of the GNU Affero General Public License as              *
 * published by the Free Software Foundation, either version 3 of the          *
 * License, or (at your option) any later version.                             *
 *                                                                             *
 * This program is distributed in the hope that it will be useful,             *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the                *
 * GNU Affero General Public License for more details.                         *
 *                                                                             *
 * You should have received a copy of the GNU Affero General Public License    *
 * along with this program. If not, see <https://www.gnu.org/licenses/>.       *
 *                                                                             *
 *******************************************************************************/

// libretroshare builds with NOGDI, which empties <wingdi.h> (its ERROR macro
// clashes with RetroShare names), but d3d9.h needs the GDI types (RGNDATA...).
// The first system header that includes <wingdi.h> closes its include guard,
// so NOGDI goes before any include, and ERROR once d3d9.h is in.
#undef NOGDI

#include "util/WinGraphicsWarmUp.h"

#include <QtGlobal>

#ifdef Q_OS_WIN

#include <windows.h>
#include <d3d9.h>
#undef ERROR

#include <chrono>
#include <thread>

#include "util/rsdebug.h"

// When Qt creates a window of type Qt::Window (the main window, Statistics...;
// not a dialog nor the splash screen), it looks up the graphics adapter with
// Direct3D 9 (QWindowsWindow::forcedScreenForGLWindow(), a workaround for
// QTBUG-50371): for the first such window of the process, and again for the
// first one after each change of the Windows settings (WM_SETTINGCHANGE). The
// first lookup loads the graphics driver, which checks the signature of its
// files: 1 to 3 s on the GUI thread when they are not in the disk cache yet.
//
// This thread makes the same lookup at start, while the login and the core
// start take their time, and keeps its Direct3D object until the process ends
// so that the driver stays loaded: Qt's lookup then finds it in memory.
void startWinGraphicsWarmUp()
{
	std::thread([]()
	{
		const auto start = std::chrono::steady_clock::now();
		IDirect3D9 *direct3D9 = nullptr;	// never released, see above

		if(HMODULE d3d9 = LoadLibraryW(L"d3d9.dll"))	// never freed, see above
		{
			typedef IDirect3D9* (WINAPI *Direct3DCreate9Function)(UINT);
			Direct3DCreate9Function create = reinterpret_cast<Direct3DCreate9Function>(
			            reinterpret_cast<void*>(GetProcAddress(d3d9, "Direct3DCreate9")));

			if(create)
				direct3D9 = create(D3D_SDK_VERSION);
		}

		if(direct3D9)
		{
			D3DADAPTER_IDENTIFIER9 identifier;
			direct3D9->GetAdapterIdentifier(0, 0, &identifier);
		}

		RsInfo() << "Graphics adapter lookup in the background: "
		         << (direct3D9 ? "done in " : "failed after ")
		         << std::chrono::duration_cast<std::chrono::milliseconds>(
		                std::chrono::steady_clock::now() - start).count()
		         << " ms";
	}).detach();
}

#else

void startWinGraphicsWarmUp()
{
}

#endif

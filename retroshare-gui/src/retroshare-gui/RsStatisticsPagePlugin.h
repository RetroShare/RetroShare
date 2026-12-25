/*******************************************************************************
 * retroshare-gui/RsStatisticsPagePlugin.h                                     *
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
#pragma once
#pragma once

class MainPage;

/**
 * Optional interface for plugins that provide a page for the Statistics window.
 *
 * A plugin class derives from it in addition to RsPlugin. Only plugins that do so
 * are asked for a page, all others are not affected. It is separate from RsPlugin
 * so that plugins which are already compiled keep working.
 *
 * A widget can only be shown in one window: do not return the same page here and
 * in RsPlugin::qt_page().
 */
class RsStatisticsPagePlugin
{
public:
	virtual ~RsStatisticsPagePlugin() {}

	/// The page to add to the Statistics window, or nullptr for none.
	/// Called once, when the window is opened for the first time.
	/// The window takes ownership of the page.
	virtual MainPage *qt_statistics_page() const = 0;
};

/*******************************************************************************
 * gui/msgs/MessagesDialogHolder.h                                             *
 *                                                                             *
 * Copyright (C) 2026 RetroShare Team <retroshare.project@gmail.com>           *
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

#ifndef _MESSAGESDIALOGHOLDER_H
#define _MESSAGESDIALOGHOLDER_H

class MessagesDialog;
class QIcon;
class QString;
class QWidget;

// A container for the logic behind plugin buttons and tabs in the MessagesDialog.
// Plugins implement this interface and return it from RsPlugin::qt_get_messages_dialog_holder().
// The MessagesDialog takes ownership of the holder.
//
// This is a separate header because MessagesDialog.h needs the generated ui_MessagesDialog.h,
// which is not available to plugins.
class MessagesDialogHolder
{
public:
	explicit MessagesDialogHolder(MessagesDialog *messagesDialog) : mMessagesDialog(messagesDialog) {}
	virtual ~MessagesDialogHolder() {}

protected:
	// Add a button to the tool bar, before the tags button. A QToolButton gets the look of the tags button.
	void addButton(QWidget *button);

	// Add a closable tab and show it. If the widget is already a tab, only show it.
	// The widget is deleted when the user closes the tab, so keep it in a QPointer.
	void addTab(QWidget *widget, const QIcon &icon, const QString &title);

protected:
	MessagesDialog *mMessagesDialog;
};

#endif

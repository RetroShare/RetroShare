/*******************************************************************************
 * retroshare-gui/src/gui/Posted/PostedCreatePostDialog.h                      *
 *                                                                             *
 * Copyright (C) 2013 by Robert Fernie       <retroshare.project@gmail.com>    *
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

#ifndef POSTEDCREATEPOSTDIALOG_H
#define POSTEDCREATEPOSTDIALOG_H

#include <QDialog>
#include <gui/common/HashBox.h>
#include "retroshare/rsposted.h"

namespace Ui {
	class PostedCreatePostDialog;
}

class PostedCreatePostDialog : public QDialog
{
    Q_OBJECT

public:
       /*!
        * @param posted        the posted service
        * @param grpId         the board group id
        * @param default_author default signing identity
        * @param existing_post if non-null, the dialog switches to edit mode and
        *                      creates a new version of the given post
        * @param parent        parent widget
        */
       explicit PostedCreatePostDialog(RsPosted* posted,
                                       const RsGxsGroupId& grpId,
                                       const RsGxsId& default_author = RsGxsId(),
                                       const RsGxsMessageId& existing_post = RsGxsMessageId(),
                                       QWidget *parent = 0);
	~PostedCreatePostDialog();

	void setTitle(const QString& title);
	void setNotes(const QString& notes);
	void setLink(const QString& link);

	static bool optimizeImage(const QImage &image, QByteArray &imagebytes, QImage &imageOpt);

private:
	QString imagefilename;
	QByteArray imagebytes;

	RsGxsMessageId mOrigPostId;
	void loadOriginalPostInfo();
       
private slots:
	void createPost();
	void addPicture();
	void pastePicture();
	void on_removeButton_clicked();
	void fileHashingFinished(QList<HashedFile> hashedFiles);
	void reject() override; //QDialog

	void setPage(int viewMode);
private:
	void processSettings(bool load);
	int viewMode();

	QString mLink;
	QString mNotes;
	RsPosted* mPosted;
	RsGxsGroupId mGrpId;

	Ui::PostedCreatePostDialog *ui;
};

#endif // POSTEDCREATEPOSTDIALOG_H

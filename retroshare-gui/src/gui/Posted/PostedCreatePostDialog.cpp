/*******************************************************************************
 * retroshare-gui/src/gui/Posted/PostedCreatePostDialog.cpp                    *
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

#include <QBuffer>
#include <QClipboard>
#include <QMessageBox>
#include <QPointer>
#include <QByteArray>
#include <QStringList>
#include <QSignalMapper>
#include <QImageReader>
#include <QFileInfo>

#include "PostedCreatePostDialog.h"
#include "ui_PostedCreatePostDialog.h"

#include "util/misc.h"
#include "util/qtthreadsutils.h"
#include "util/RichTextEdit.h"
#include "gui/feeds/SubFileItem.h"
#include "util/rsdir.h"

#include "gui/settings/rsharesettings.h"
#include "BoardPostImageHelper.h"
#include <QBuffer>

#include <iostream>
#include <gui/RetroShareLink.h>
#include <util/imageutil.h>
#include "gui/common/FilesDefs.h"
#include "gui/gxs/GxsIdDetails.h"

/* View Page */
#define VIEW_POST   0
#define VIEW_IMAGE  1
#define VIEW_LINK   2
/* View Image */
#define IMG_ATTACH  0
#define IMG_PICTURE 1

const int MAXMESSAGESIZE = 199000;

PostedCreatePostDialog::PostedCreatePostDialog(RsPosted *posted, const RsGxsGroupId& grpId, const RsGxsId& default_author, const RsGxsMessageId& existing_post, QWidget *parent):
	QDialog(parent, Qt::WindowSystemMenuHint | Qt::WindowTitleHint | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint),
	mPosted(posted), mGrpId(grpId), mOrigPostId(existing_post),
	ui(new Ui::PostedCreatePostDialog)
{
	ui->setupUi(this);
	Settings->loadWidgetInformation(this);

	connect(ui->postButton, SIGNAL(clicked()), this, SLOT(createPost()));
	connect(ui->addPicButton, SIGNAL(clicked() ), this , SLOT(addPicture()));
	connect(ui->pasteButton, SIGNAL(clicked() ), this , SLOT(pastePicture()));
	connect(ui->RichTextEditWidget, SIGNAL(textSizeOk(bool)),ui->postButton, SLOT(setEnabled(bool)));

	ui->headerFrame->setHeaderImage(FilesDefs::getPixmapFromQtResourcePath(":/icons/png/postedlinks.png"));
	if(!mOrigPostId.isNull()) {
		ui->headerFrame->setHeaderText(tr("Edit Post"));
		ui->postButton->setText(tr("Update"));
	} else {
		ui->headerFrame->setHeaderText(tr("Create a new Post"));
	}

	setAttribute ( Qt::WA_DeleteOnClose, true );

	ui->RichTextEditWidget->setPlaceHolderTextPosted();

	ui->hashBox->setAutoHide(true);
	ui->hashBox->setDefaultTransferRequestFlags(RS_FILE_REQ_ANONYMOUS_ROUTING);
	connect(ui->hashBox, SIGNAL(fileHashingFinished(QList<HashedFile>)), this, SLOT(fileHashingFinished(QList<HashedFile>)));
	ui->sizeWarningLabel->setText(QString("Post size is limited to %1 KB, pictures will be downscaled.").arg(MAXMESSAGESIZE / 1024));
	
	/* fill in the available OwnIds for signing */
    ui->idChooser->loadIds(IDCHOOSER_ID_REQUIRED, default_author);

	QSignalMapper *signalMapper = new QSignalMapper(this);
	connect(ui->viewPostButton, SIGNAL(clicked()), signalMapper, SLOT(map()));
	connect(ui->viewImageButton, SIGNAL(clicked()), signalMapper, SLOT(map()));
	connect(ui->viewLinkButton, SIGNAL(clicked()), signalMapper, SLOT(map()));

	signalMapper->setMapping(ui->viewPostButton, VIEW_POST);
	signalMapper->setMapping(ui->viewImageButton, VIEW_IMAGE);
	signalMapper->setMapping(ui->viewLinkButton, VIEW_LINK);
	connect(signalMapper, SIGNAL(mapped(int)), this, SLOT(setPage(int)));
	
	ui->removeButton->hide();
	ui->stackedWidgetPicture->setCurrentIndex(IMG_ATTACH);

	/* load settings */
	processSettings(true);

    // Override the default ID, if supplied, since it is changed by processSettings

    if(!default_author.isNull())
    {
        ui->idChooser->setChosenId(default_author);

        // should we save the ID in the settings here? I'm not sure we want this.
    }

    if(!mOrigPostId.isNull()) {
        loadOriginalPostInfo();
    }
}

void PostedCreatePostDialog::loadOriginalPostInfo()
{
    QPointer<PostedCreatePostDialog> self(this);
    RsGxsGroupId grpId = mGrpId;
    RsGxsMessageId origPostId = mOrigPostId;
    RsPosted *postedService = mPosted ? mPosted : rsPosted;

    RsThread::async([self, grpId, origPostId, postedService]() {
        std::vector<RsPostedPost> posts;
        std::vector<RsGxsComment> comments;
        std::vector<RsGxsVote> votes;

        if(!postedService || !postedService->getBoardContent(grpId, std::set<RsGxsMessageId>({origPostId}), posts, comments, votes) || posts.size() != 1) {
            std::cerr << "PostedCreatePostDialog::loadOriginalPostInfo: cannot get post data for board " << grpId << " and post " << origPostId << std::endl;
            return;
        }

        RsQThreadUtils::postToObject([self, grpId, origPostId, posts]() {
            if(!self) {
                return;
            }

            const RsPostedPost& post = posts[0];
            if(post.mMeta.mGroupId != grpId || post.mMeta.mMsgId != origPostId) {
                std::cerr << "PostedCreatePostDialog::loadOriginalPostInfo() ERROR INVALID post ID or board ID" << std::endl;
                return;
            }

            self->ui->titleEdit->setText(QString::fromUtf8(post.mMeta.mMsgName.c_str()));
            self->ui->RichTextEditWidget->setText(QString::fromUtf8(post.mNotes.c_str()));
            self->ui->linkEdit->setText(QString::fromUtf8(post.mLink.c_str()));

            if(post.mImage.mData != NULL && post.mImage.mSize > 0) {
                QPixmap pixmap;
                GxsIdDetails::loadPixmapFromData(post.mImage.mData, post.mImage.mSize, pixmap, GxsIdDetails::ORIGINAL);
                self->ui->imageLabel->setPixmap(pixmap);
                self->ui->stackedWidgetPicture->setCurrentIndex(IMG_PICTURE);
                self->ui->removeButton->show();

                self->imagebytes.clear();
                self->imagebytes.append(reinterpret_cast<const char*>(post.mImage.mData), static_cast<int>(post.mImage.mSize));
            }
        }, self.data());
    });
}

PostedCreatePostDialog::~PostedCreatePostDialog()
{
	Settings->saveWidgetInformation(this);
	
	// save settings
	processSettings(false);

	delete ui;
}

void PostedCreatePostDialog::processSettings(bool load)
{
	Settings->beginGroup(QString("PostedCreatePostDialog"));

	if (load) {
		// load last used Stacked Page
		setPage(Settings->value("viewPage", VIEW_POST).toInt());
	} else {
		// save settings

		// store last used Page
		Settings->setValue("viewPage", viewMode());
	}

	Settings->endGroup();
}

void PostedCreatePostDialog::createPost()
{
	if(ui->titleEdit->text().isEmpty()) {
		/* error message */
		QMessageBox::warning(this, "RetroShare", tr("Please add a Title"), QMessageBox::Ok, QMessageBox::Ok);
		return; //Don't add  a empty title!!
	}

	RsGxsId authorId;
	switch (ui->idChooser->getChosenId(authorId)) {
		case GxsIdChooser::KnowId:
		case GxsIdChooser::UnKnowId:
		break;
		case GxsIdChooser::NoId:
		case GxsIdChooser::None:
		default:
		std::cerr << "PostedCreatePostDialog::createPost() ERROR GETTING AuthorId!, Post Failed";
		std::cerr << std::endl;

		QMessageBox::warning(this, tr("RetroShare"),tr("Please create or choose a Signing Id first"), QMessageBox::Ok, QMessageBox::Ok);

		return;
	}//switch (ui->idChooser->getChosenId(authorId))

	RsPostedPost post;
	post.mMeta.mGroupId = mGrpId;
	post.mLink = std::string(ui->linkEdit->text().toUtf8());

	std::string title = ui->titleEdit->text().toStdString();
 	std::string notes;
	if(!ui->RichTextEditWidget->toPlainText().trimmed().isEmpty()) {
		notes = ui->RichTextEditWidget->toHtml().toStdString();
	}
    
	// >>> ADDED: Parse link as RsUrl to satisfy the restored createPostV2 signature
	std::string linkStr = ui->linkEdit->text().toStdString();
	RsUrl link;
	link.fromString(linkStr);
    // <<< END ADDED

	RsGxsImage image;
	if(imagebytes.size() > 0) {
		image.copy((uint8_t *) imagebytes.data(), imagebytes.size());
	}
	
	if(!ui->RichTextEditWidget->toPlainText().trimmed().isEmpty()) {
		QString text;
		text = ui->RichTextEditWidget->toHtml();
		post.mNotes = std::string(text.toUtf8());
	}

	post.mMeta.mAuthorId = authorId;
	post.mMeta.mMsgName = std::string(ui->titleEdit->text().toUtf8());
	
	if(imagebytes.size() > 0)
	{
		// send posted image
		post.mImage.copy((uint8_t *) imagebytes.data(), imagebytes.size());
	}	

	int msgsize = post.mLink.length() + post.mMeta.mMsgName.length() + post.mNotes.length() + imagebytes.size();
	if(msgsize > MAXMESSAGESIZE) {
		QString errormessage = QString(tr("Message is too large.<br />actual size: %1 bytes, maximum size: %2 bytes.")).arg(msgsize).arg(MAXMESSAGESIZE);
		QMessageBox::warning(this, "RetroShare", errormessage, QMessageBox::Ok, QMessageBox::Ok);
		return;
	}

    QPointer<PostedCreatePostDialog> self(this);
    RsGxsGroupId grpIdCopy = mGrpId;
    RsGxsMessageId origIdCopy = mOrigPostId;
    RsPosted *postedService = mPosted ? mPosted : rsPosted;

    RsThread::async([self, postedService, grpIdCopy, title, link, notes, authorId, image, origIdCopy]() {
        RsGxsMessageId post_id;
        std::string error_message;

        // >>> MODIFIED: Use createPostV2 instead of createPost, passing origId and capturing error_message
        bool res = postedService && postedService->createPostV2(grpIdCopy, title, link, notes, authorId, image, origIdCopy, post_id, error_message);
        // <<< END MODIFIED

        RsQThreadUtils::postToObject([self, res, error_message]() {
            if(!res) {
                // >>> MODIFIED: Show the specific error_message from the backend instead of a generic one
                QString errorMsg = QString::fromStdString(error_message);
                if(errorMsg.isEmpty()) {
                    errorMsg = tr("An error occurred while processing the post.");
                }
                QMessageBox::critical(nullptr, tr("Error"), errorMsg);
                // <<< END MODIFIED
                return;
            }
            if(self) {
                self->accept();
            }
        }, qApp);
    });
}

void PostedCreatePostDialog::fileHashingFinished(QList<HashedFile> hashedFiles)
{
	if(hashedFiles.length() > 0) { //It seems like it returns 0 if hashing cancelled
		HashedFile hashedFile = hashedFiles[0]; //Should be exactly one file
		RetroShareLink link;
		link = RetroShareLink::createFile(hashedFile.filename, hashedFile.size, QString::fromStdString(hashedFile.hash.toStdString()));
		ui->linkEdit->setText(link.toString());
	}
	ui->postButton->setEnabled(true);
	ui->addPicButton->setEnabled(true);
}

void PostedCreatePostDialog::addPicture()
{	
	imagefilename = "";
	imagebytes.clear();
	QPixmap empty;
	ui->imageLabel->setPixmap(empty);

	// select a picture file
	if (misc::getOpenFileName(window(), RshareSettings::LASTDIR_IMAGES, tr("Load Picture File"), "Pictures (*.png *.xpm *.jpg *.jpeg *.gif *.webp )", imagefilename)) {
		// Check file size for animated images BEFORE loading
		QFileInfo fileInfo(imagefilename);
		QImageReader reader(imagefilename);
		QString format = reader.format().toUpper();
		int frameCount = reader.imageCount();
		
		// Validate animated GIF/WEBP size (194KB limit)
		if ((format == "GIF" || format == "WEBP") && frameCount > 1) {
			if (fileInfo.size() > BoardPostImageHelper::MAX_ANIMATED_SIZE) {
				QMessageBox::warning(this, tr("Image Too Large"),
					tr("Animated images must be under 194KB. This image is %1KB.\n\n"
					   "Please use a smaller animated image or a static image instead.")
						.arg(fileInfo.size() / 1024));
				imagefilename = "";
				return;
			}
			
			// For animated images: load raw data without optimization to preserve animation
			QFile file(imagefilename);
			if (file.open(QIODevice::ReadOnly)) {
				imagebytes = file.readAll();
				file.close();
				
				// Validate the image is actually loadable
				QImage image;
				if (!image.load(imagefilename)) {
					QMessageBox::warning(this, tr("Invalid Image"),
						tr("The selected animated image is corrupted or invalid."));
					imagefilename = "";
					imagebytes.clear();
					return;
				}
				
				// Show first frame as preview
				ui->imageLabel->setPixmap(QPixmap::fromImage(image));
				ui->stackedWidgetPicture->setCurrentIndex(IMG_PICTURE);
				ui->removeButton->show();
			} else {
				QMessageBox::warning(this, tr("Error"), tr("Could not read animated image file."));
				imagefilename = "";
				return;
			}
		} else {
			// For static images: use normal optimization
			QImage image;
			if (image.load(imagefilename) == false) {
				fprintf (stderr, "RsHtml::makeEmbeddedImage() - image \"%s\" can't be load\n", imagefilename.toLatin1().constData());
				imagefilename = "";
				return;
			}

			QImage opt;
			if (optimizeImage(image, imagebytes, opt)) {
				ui->imageLabel->setPixmap(QPixmap::fromImage(opt));
				ui->stackedWidgetPicture->setCurrentIndex(IMG_PICTURE);
				ui->removeButton->show();
			} else {
				imagefilename = "";
				imagebytes.clear();
				return;
			}
		}
	}

	//Do we need to hash the image?
	QMessageBox::StandardButton answer;
	answer = QMessageBox::question(this, tr("Post image"), tr("Do you want to share and link the original image?"), QMessageBox::Yes|QMessageBox::No);
	if (answer == QMessageBox::Yes) {
		if(!ui->linkEdit->text().trimmed().isEmpty()) {
			answer = QMessageBox::question(this, tr("Post image"), tr("You already added a link.<br />Do you want to replace it?"), QMessageBox::Yes|QMessageBox::No);
		}
	}

	//If still yes then link it
	if(answer == QMessageBox::Yes) {
		ui->postButton->setEnabled(false);
		ui->addPicButton->setEnabled(false);
		QStringList files;
		files.append(imagefilename);
		ui->hashBox->addAttachments(files,RS_FILE_REQ_ANONYMOUS_ROUTING);
	}
	

}

void PostedCreatePostDialog::pastePicture()
{
	imagefilename = "";
	imagebytes.clear();
	QPixmap empty;
	ui->imageLabel->setPixmap(empty);

	// paste picture from clipboard
	const QClipboard *clipboard = QApplication::clipboard();
	const QMimeData *mimeData = clipboard->mimeData();

	QImage image;
	if (mimeData->hasImage()) {
		image = (qvariant_cast<QImage>(mimeData->imageData()));

		QImage opt;
		if (optimizeImage(image, imagebytes, opt)) {
			ui->imageLabel->setPixmap(QPixmap::fromImage(opt));
			ui->stackedWidgetPicture->setCurrentIndex(IMG_PICTURE);
			ui->removeButton->show();
		} 
	} else {
		QMessageBox::information(nullptr,tr("No clipboard image found."),tr("There is no image data in the clipboard to paste"));
		imagefilename = "";
		imagebytes.clear();
		return;
	}
}

bool PostedCreatePostDialog::optimizeImage(const QImage &image, QByteArray &imagebytes, QImage &imageOpt)
{
	// Leave space for other stuff
	return ImageUtil::optimizeSizeBytes(imagebytes, image, imageOpt, "JPG", 640*480, MAXMESSAGESIZE - 2000);
}

int PostedCreatePostDialog::viewMode()
{
	if (ui->viewPostButton->isChecked()) {
		return VIEW_POST;
	} else if (ui->viewImageButton->isChecked()) {
		return VIEW_IMAGE;
	} else if (ui->viewLinkButton->isChecked()) {
		return VIEW_LINK;
	}

	/* Default */
	return VIEW_POST;
}

void PostedCreatePostDialog::setPage(int viewMode)
{
	if( (viewMode < 0) || (viewMode > ui->stackedWidget->count()-1) )
		viewMode = VIEW_POST;

	ui->stackedWidget->setCurrentIndex(viewMode);

	ui->viewPostButton ->setChecked(viewMode==VIEW_POST);
	ui->viewImageButton->setChecked(viewMode==VIEW_IMAGE);
	ui->viewLinkButton ->setChecked(viewMode==VIEW_LINK);

}

void PostedCreatePostDialog::on_removeButton_clicked()
{
	imagefilename = "";
	imagebytes.clear();
	ui->imageLabel->setPixmap(QPixmap());
	ui->removeButton->hide();
	ui->stackedWidgetPicture->setCurrentIndex(IMG_ATTACH);
}

void PostedCreatePostDialog::reject()
{
    if(QMessageBox::warning(nullptr,tr("Close this window?"),tr("Do you really want to discard your post?"),QMessageBox::Yes,QMessageBox::No) == QMessageBox::No)
        return;

    QDialog::reject();
}

void PostedCreatePostDialog::setTitle(const QString& title)
{
	ui->titleEdit->setText(title);
}

void PostedCreatePostDialog::setNotes(const QString& notes)
{
	ui->RichTextEditWidget->setText(notes);
}

void PostedCreatePostDialog::setLink(const QString& link)
{
	ui->linkEdit->setText(link);
}

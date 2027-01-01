/*******************************************************************************
 * gui/MessagesDialog.h                                                        *
 *                                                                             *
 * Copyright (c) 2006 Crypton          <retroshare.project@gmail.com>          *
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

#ifndef _MESSAGESDIALOG_H
#define _MESSAGESDIALOG_H

#include <QSortFilterProxyModel>

#include <retroshare/rsevents.h>
#include <retroshare-gui/mainpage.h>
#include "util/FontSizeHandler.h"

#include "ui_MessagesDialog.h"

#define IMAGE_MESSAGES          ":/icons/png/message.png"

class RSTreeWidgetItemCompareRole;
class MessageWidget;
class MessagesDialogHolder;
class QTreeWidgetItem;
class RsMessageModel;
class MessageSortFilterProxyModel ;

class MessagesDialog : public MainPage
{
  Q_OBJECT

  Q_PROPERTY(QColor textColorInbox READ textColorInbox WRITE setTextColorInbox)

public:
  /** Default Constructor */
  MessagesDialog(QWidget *parent = 0);
  /** Default Destructor */
  ~MessagesDialog();

  virtual QIcon iconPixmap() const override { return QIcon(IMAGE_MESSAGES) ; } //MainPage
  virtual QString pageName() const override { return tr("Mail") ; } //MainPage
  virtual QString helpText() const override { return ""; } //MainPage

// replaced by shortcut
//  virtual void keyPressEvent(QKeyEvent *) ;

  QColor textColorInbox() const { return mTextColorInbox; }

  void setTextColorInbox(QColor color) { mTextColorInbox = color; }

  // Used by plugins, see MessagesDialogHolder
  void addPluginButton(QWidget *button);
  void addPluginTab(QWidget *widget, const QIcon &icon, const QString &title);

protected:
  virtual UserNotify *createUserNotify(QObject *parent) override; //MainPage
  bool eventFilter(QObject *obj, QEvent *ev) override; //MainPage
  int getSelectedMessages(QList<QString>& mid);

public slots:
  //void insertMessages();
  void messageRemoved();
  void preModelUpdate();
  void postModelUpdate();

private slots:
  /** Create the context popup menu and it's submenus */
  void messageTreeWidgetCustomPopupMenu(QPoint point);
  void folderlistWidgetCustomPopupMenu(QPoint);
  void showAuthorInPeopleTab();
  void sortColumn(int col,Qt::SortOrder so);

  void changeBox(int newrow);
  void changeQuickView(int newrow);
  void resetQuickView(const QModelIndex& i);
  void updateCurrentMessage();
  void clicked(const QModelIndex&);
  void doubleClicked(const QModelIndex&);
  void currentChanged(const QModelIndex& new_proxy_index, const QModelIndex &old_proxy_index);

  void newmessage();
  void openAsWindow();
  void openAsTab();
  void editmessage();

  void removemessage();
  void undeletemessage();

  void markAsRead();
  void markAsUnread();
  void markWithStar(bool checked);
  void markWithJunk(bool checked);

  void emptyTrash();

  void filterChanged(const QString &text);
  void filterColumnChanged(int column);
  
  void tagAboutToShow();
  void tagSet(int tagId, bool set);
  void tagRemoveAll();

  void tabChanged(int tab);
  void tabCloseRequested(int tab);

private:
    void handleEvent_main_thread(std::shared_ptr<const RsEvent> event);
    void handleTagEvent_main_thread(std::shared_ptr<const RsEvent> event);

  void updateInterface();

  void connectActions();

  void updateMessageSummaryList();
  void insertMsgTxtAndFiles(const QModelIndex& proxy_index = QModelIndex());

  bool getCurrentMsg(std::string &cid, std::string &mid);
  void setMsgAsReadUnread(const QList<QTreeWidgetItem *> &items, bool read);

  int getSelectedMsgCount (QList<QModelIndex> *items, QList<QModelIndex> *itemsRead, QList<QModelIndex> *itemsUnread, QList<QModelIndex> *itemsStar, QList<QModelIndex> *itemsJunk);
  bool isMessageRead(const QModelIndex &real_index);
  bool hasMessageStar(const QModelIndex &index);
  bool hasMessageSpam(const QModelIndex &index);

  void processSettings(bool load);

  void fillQuickView();

  void closeTab(const std::string &msgId);

  bool inProcessSettings;
  bool inChange;
  int lockUpdate; // use with LockUpdate

  // enum { LIST_NOTHING, LIST_BOX, LIST_QUICKVIEW } listMode;

  std::string mCurrMsgId;
  int mLastCurrentQuickViewRow;

  // timer and index for showing message
  QTimer *timer;
  int timerIndex;

  //RSTreeWidgetItemCompareRole *mMessageCompareRole;

  MessageWidget *msgWidget;
  RsMessageModel *mMessageModel;
  MessageSortFilterProxyModel *mMessageProxyModel;

  /* Color definitions (for standard see default.qss) */
  QColor mTextColorInbox;

  /** Qt Designer generated object */
  Ui::MessagesDialog ui;

  QList<QString> mTmpSavedSelectedIds;
  QString mTmpSavedCurrentId;
  QModelIndex lastSelectedIndex;

  RsEventsHandlerId_t mEventHandlerId;
  RsEventsHandlerId_t mTagEventHandlerId;

  FontSizeHandler mFontSizeHandler;

  QList<MessagesDialogHolder*> mMessagesDialogHolder;
};

#endif


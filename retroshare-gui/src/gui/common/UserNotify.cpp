/*******************************************************************************
 * retroshare-gui/src/gui/common/UserNotify.cpp                                *
 *                                                                             *
 * Copyright (c) 2012, RetroShare Team <retroshare.project@gmail.com>          *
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

#include <QApplication>
#include <QIconEngine>
#include <QMenu>
#include <QPainter>
#include <QToolBar>
#include <QToolButton>

#include "UserNotify.h"
#include "rshare.h"
#include "gui/RsGUIEventManager.h"
#include "gui/settings/rsharesettings.h"

namespace
{

/* Icon with the number of new items in a badge at the bottom right corner.
 * The badge is painted at the requested size, so it stays sharp when the icon size or the DPI changes. */
class BadgeIconEngine : public QIconEngine
{
public:
	BadgeIconEngine(const QIcon &icon, unsigned int count)
	    : mIcon(icon), mText(count > 99 ? QString("99+") : QString::number(count)) {}

	QIconEngine *clone() const override { return new BadgeIconEngine(*this); }

	// Report the size of the plain icon, so that items don't change their size when the badge appears.
	QSize actualSize(const QSize &size, QIcon::Mode mode, QIcon::State state) override
	{
		return mIcon.actualSize(size, mode, state);
	}

	QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
	{
		QPixmap result(size);
		result.fill(Qt::transparent);
		QPainter painter(&result);
		paint(&painter, QRect(QPoint(0, 0), size), mode, state);
		return result;
	}

	void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State state) override
	{
		mIcon.paint(painter, rect, Qt::AlignCenter, mode, state);

		// The icon can be smaller than the requested size, keep the badge attached to it.
		QRectF iconRect(QPointF(0, 0), mIcon.actualSize(rect.size(), mode, state));
		iconRect.moveCenter(QRectF(rect).center());
		const qreal size = qMin(iconRect.width(), iconRect.height());
		if (size <= 0)
			return;

		const bool showText = size >= 16; // smaller icons only get a dot
		const qreal border = qMax(1.0, size / 32);
		const qreal height = qMax(size * 0.5, qMin(size * 0.65, 12.0));
		qreal width = height;

		QFont font = QApplication::font();
		font.setBold(true);
		font.setPixelSize(qMax(1, qRound(height * 0.7)));

		if (showText) {
			const qreal maxTextWidth = iconRect.width() - 2 * border;
			while (font.pixelSize() > 6 && QFontMetricsF(font).boundingRect(mText).width() > maxTextWidth)
				font.setPixelSize(font.pixelSize() - 1);

			width = qBound(height, QFontMetricsF(font).boundingRect(mText).width() + height * 0.45, iconRect.width());
		}

		// The border is painted half outside of the rect.
		const QRectF badge(iconRect.right() - width + border / 2, iconRect.bottom() - height + border / 2, width - border, height - border);

		painter->save();
		painter->setRenderHint(QPainter::Antialiasing);
		painter->setPen(QPen(Qt::white, border));
		painter->setBrush(QColor(0xE2, 0x1D, 0x3A)); // same red as the text counter
		painter->drawRoundedRect(badge, badge.height() / 2, badge.height() / 2);

		if (showText) {
			// Center the visible digits, Qt::AlignCenter would include the unused descent.
			const QRectF textRect = QFontMetricsF(font).tightBoundingRect(mText);
			painter->setFont(font);
			painter->drawText(badge.center() - textRect.center(), mText);
		}
		painter->restore();
	}

private:
	QIcon mIcon;
	QString mText;
};

} // namespace

UserNotify::UserNotify(QObject *parent)
    : QObject(parent)
    , mMainToolButton(nullptr), mMainAction(nullptr)
    , mListItem(nullptr), mTrayIcon(nullptr)
    , mNotifyIcon(nullptr), mNewCount(0)
    , mLastBlinking(false)
{
	connect(rApp, SIGNAL(blink(bool)), this, SLOT(blink(bool)));

	/* The counter style or the tool button style may have changed */
	connect(RsGUIEventManager::getInstance(), &RsGUIEventManager::settingsChanged, this, &UserNotify::update);
}

UserNotify::~UserNotify()
{
}

bool UserNotify::notifyEnabled()
{
	QString group;
	if (!hasSetting(NULL, &group) || group.isEmpty()) {
		return false;
	}

	return Settings->valueFromGroup(group, "TrayNotifyEnable", true).toBool();
}

bool UserNotify::notifyCombined()
{
	QString group;
	if (!hasSetting(NULL, &group) || group.isEmpty()) {
		return false;
	}

	return Settings->valueFromGroup(group, "TrayNotifyCombined", false).toBool();
}

bool UserNotify::notifyBlink()
{
	QString group;
	if (!hasSetting(NULL, &group) || group.isEmpty()) {
		return false;
	}

	return Settings->valueFromGroup(group, "TrayNotifyBlink", false).toBool();
}

void UserNotify::setNotifyEnabled(bool enabled, bool combined, bool blink)
{
	QString group;
	if (!hasSetting(NULL, &group) || group.isEmpty()) {
		return;
	}

	Settings->beginGroup(group);
	Settings->setValue("TrayNotifyEnable", enabled);
	Settings->setValue("TrayNotifyCombined", combined);
	Settings->setValue("TrayNotifyBlink", blink);
	Settings->endGroup();
}

void UserNotify::initialize(QToolBar *mainToolBar, QAction *mainAction, QListWidgetItem *listItem)
{
	mMainAction = mainAction;
	if (mMainAction) {
		mButtonText = mMainAction->text();
		if (mainToolBar) {
			mMainToolButton = dynamic_cast<QToolButton*>(mainToolBar->widgetForAction(mMainAction));
		}
	}
	mListItem = listItem;
	if (mListItem && mMainAction) {
		mButtonText = mMainAction->text();
	}
}

void UserNotify::createIcons(QMenu *notifyMenu)
{
#define DELETE_OBJECT(x) if (x) { delete(x); x = nullptr; }

	/* Create systray icons or actions */
	if (notifyEnabled()) {
		if (notifyCombined()) {
			DELETE_OBJECT(mTrayIcon);

			if (mNotifyIcon == nullptr) {
				mNotifyIcon = notifyMenu->addAction(getIcon(), "", this, SLOT(trayIconClicked()));
				mNotifyIcon->setVisible(false);
				connect(mNotifyIcon, SIGNAL(hovered()), this, SLOT(trayIconHovered()));
			}
		} else {
			DELETE_OBJECT(mNotifyIcon);

			if (mTrayIcon == NULL) {
				/* Create the tray icon for messages */
				mTrayIcon = new QSystemTrayIcon(this);
#ifdef Q_OS_WIN
#if QT_VERSION >= QT_VERSION_CHECK (5, 10, 0)
				// Set tray icon visible to hide it again with ::hide.
				// ::hide or ::setVisible(false) does nothing when QSystemTrayIcon is hidden.
				mTrayIcon->show();
#endif
#endif
				mTrayIcon->setIcon(getIcon());
#ifdef Q_OS_WIN
#if QT_VERSION >= QT_VERSION_CHECK (5, 10, 0)
				// Hide tray icon as workaround for Qt 5.10.0 (Windows only?)
				// QSystemTrayIcon is initially not visible but the icon gets visible after the call to ::setIcon.
				mTrayIcon->hide();
#endif
#endif
				connect(mTrayIcon, SIGNAL(activated(QSystemTrayIcon::ActivationReason)), this, SLOT(trayIconClicked(QSystemTrayIcon::ActivationReason)));
			}
		}
	} else {
		DELETE_OBJECT(mTrayIcon);
		DELETE_OBJECT(mNotifyIcon);
	}

#undef DELETE_OBJECT
}

void UserNotify::updateIcon()
{
	startUpdate();
}

void UserNotify::startUpdate()
{
	update();
}

void UserNotify::update()
{
	unsigned int count = getNewCount();

	const QIcon icon = getMainIcon(count > 0);

	/* The number is either shown in a badge on the icon or in the text.
	 * Without a visible icon there is no place for a badge, so the text is used. */
	const bool useBadge = Settings->getNotifyCounterStyle() == RshareSettings::NotifyCounter_Badge && !icon.isNull();
	const bool buttonHasIcon = Settings->getToolButtonStyle() != Qt::ToolButtonTextOnly;
	const bool buttonBadge = count > 0 && useBadge && buttonHasIcon;
	const bool buttonText = count > 0 && !buttonBadge;
	const bool listBadge = count > 0 && useBadge;
	const bool listText = count > 0 && !listBadge;

	const QIcon badgeIcon = listBadge ? QIcon(new BadgeIconEngine(icon, count)) : icon;
	const QString counterText = QString("%1 (%2)").arg(mButtonText).arg(count);
	const QString counterToolTip = (count > 0) ? QString("%1 (%2)").arg(mButtonText, getNotifyMessage(count > 1).arg(count)) : mButtonText;

	if (mMainAction) {
		mMainAction->setIcon(buttonBadge ? badgeIcon : icon);
		mMainAction->setText(buttonText ? counterText : mButtonText);
		mMainAction->setToolTip(counterToolTip);

		QFont font = mMainAction->font();
		font.setBold(count > 0);
		mMainAction->setFont(font);
	}

	if (mListItem) {
		mListItem->setIcon(badgeIcon);
		mListItem->setText(listText ? counterText : mButtonText);
		// The badge is limited to 99+, show the exact number in the tooltip.
		mListItem->setToolTip(listBadge ? counterToolTip : QString());

		QFont font = mListItem->font();
		font.setBold(count > 0);
		mListItem->setFont(font);
	}
	if (mMainToolButton) {
		mMainToolButton->setStyleSheet(buttonText ? "QToolButton { color: #E21D3A; }" : "");

		QFont font = mMainToolButton->font();
		font.setBold(count > 0);
		mMainToolButton->setFont(font);
	}

	if (mTrayIcon) {
		if (count) {
			mTrayIcon->setToolTip("RetroShare\n" + getTrayMessage(count > 1).arg(count));
			mTrayIcon->show();
		} else {
			mTrayIcon->hide();
		}
	}

	if (mNotifyIcon) {
		mNotifyIcon->setData(count);
		if (count) {
			mNotifyIcon->setText(getNotifyMessage(count > 1).arg(count));
			mNotifyIcon->setVisible(true);
		} else {
			mNotifyIcon->setVisible(false);
		}
	}

	if (mNewCount != count) {
		emit countChanged();
	}

	mNewCount = count;
}

QString UserNotify::getTrayMessage(bool plural)
{
	return plural ? tr("You have %1 new messages") : tr("You have %1 new message");
}

QString UserNotify::getNotifyMessage(bool plural)
{
	return plural ? tr("%1 new messages") : tr("%1 new message");
}

void UserNotify::trayIconClicked(QSystemTrayIcon::ActivationReason e)
{
	if (e == QSystemTrayIcon::Trigger || e == QSystemTrayIcon::DoubleClick || e == QSystemTrayIcon::Context) {
		iconClicked();
	}
}

void UserNotify::trayIconHovered()
{
	iconHovered();
}

void UserNotify::blink(bool on)
{
	if (mTrayIcon) {
		bool blinking = notifyBlink();

		if (blinking) {
			/* blink icon */
			mTrayIcon->setIcon(on ? getIcon() : QIcon());
		} else {
			if (mLastBlinking) {
				/* reset icon */
				mTrayIcon->setIcon(getIcon());
			}
		}

		mLastBlinking = blinking;
	}
}

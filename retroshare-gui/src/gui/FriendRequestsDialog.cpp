/*******************************************************************************
 * gui/FriendRequestsDialog.cpp                                                *
 *                                                                             *
 * Copyright (C) 2026 Retroshare Team <retroshare.project@gmail.com>           *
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

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QDateTime>
#include <QVariant>
#include <QVariantMap>
#include <QPixmap>
#include <QMessageBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <retroshare/rspeers.h>

#include "FriendRequestsDialog.h"
#include "gui/common/RSFeedWidget.h"
#include "gui/feeds/SecurityItem.h"
#include "gui/chat/ChatDialog.h"
#include "settings/rsharesettings.h"
#include "util/qtthreadsutils.h"

namespace
{

/* A null RsPeerId/RsPgpId serializes to an all-zero hex string, not "".
 * Normalize such ids to "" so they never match a real peer; otherwise a
 * single rejected pgp-only entry would poison the rejected set with the
 * all-zero id and suppress every other pgp-only entry forever. */
bool isNullIdString(const QString &id)
{
	if (id.isEmpty())
		return true;
	for (const QChar &c : id)
		if (c != QLatin1Char('0'))
			return false;
	return true;
}

QString normalizeIdString(const QString &id)
{
	return isNullIdString(id) ? QString() : id;
}

template<typename IdType>
QString idToString(const IdType &id)
{
	return id.isNull() ? QString() : QString::fromStdString(id.toStdString());
}

bool hasAnyId(const AttemptEntry &entry)
{
	return !entry.pgpId.isEmpty() || !entry.sslId.isEmpty();
}

/* Fill still-empty fields of @p stored from @p incoming (ids learned on a
 * later attempt must not be lost, or the entry could resurrect after the
 * user rejected it and only the stale copy was remembered). */
void mergeAttempt(AttemptEntry &stored, const AttemptEntry &incoming)
{
	if (stored.pgpId.isEmpty() && !incoming.pgpId.isEmpty())
		stored.pgpId = incoming.pgpId;
	if (stored.sslId.isEmpty() && !incoming.sslId.isEmpty())
		stored.sslId = incoming.sslId;
	if (!incoming.sslCn.isEmpty())
		stored.sslCn = incoming.sslCn;
	if (!incoming.locator.isEmpty())
		stored.locator = incoming.locator;
	if (incoming.timestamp > stored.timestamp)
		stored.timestamp = incoming.timestamp;
}

} /* anonymous namespace */

FriendRequestsDialog::FriendRequestsDialog(QWidget *parent)
    : QWidget(parent), mAuthEventHandlerId(0), mFriendEventHandlerId(0)
{
	QVBoxLayout *vLayout = new QVBoxLayout(this);
	vLayout->setContentsMargins(0, 0, 0, 0);
	vLayout->setSpacing(0);

	/* Header bar */
	QHBoxLayout *hLayout = new QHBoxLayout();
	hLayout->setContentsMargins(6, 4, 6, 4);
	hLayout->setSpacing(6);

	QLabel *headerIcon = new QLabel(this);
	headerIcon->setPixmap(QPixmap(":/images/user/user_request48.png").scaled(24, 24, Qt::KeepAspectRatio, Qt::SmoothTransformation));
	headerIcon->setMaximumSize(24, 24);
	hLayout->addWidget(headerIcon);

	QLabel *headerLabel = new QLabel(tr("Friend Requests"), this);
	QFont headerFont = headerLabel->font();
	headerFont.setPointSize(11);
	headerFont.setBold(true);
	headerLabel->setFont(headerFont);
	hLayout->addWidget(headerLabel);

	hLayout->addStretch();

	mClearAllButton = new QPushButton(tr("Clear All"), this);
	mClearAllButton->setToolTip(tr("Remove all entries and ignore these peers in future"));
	connect(mClearAllButton, SIGNAL(clicked()), this, SLOT(clearAll()));
	hLayout->addWidget(mClearAllButton);

	vLayout->addLayout(hLayout);

	/* Feed widget */
	mFeedWidget = new RSFeedWidget(this);
	mFeedWidget->setPlaceholderText(tr("No friend requests"));
	mFeedWidget->setSortRole(FEED_TREEWIDGET_SORTROLE, Qt::DescendingOrder);
	vLayout->addWidget(mFeedWidget);

	connect(mFeedWidget, SIGNAL(feedCountChanged()), this, SLOT(updateCount()));

	setLayout(vLayout);

	/* Register event handlers */
	rsEvents->registerEventsHandler(
	    [this](std::shared_ptr<const RsEvent> event) {
		    handleAuthSslEvent(event);
	    },
	    mAuthEventHandlerId, RsEventType::AUTHSSL_CONNECTION_AUTENTICATION);

	rsEvents->registerEventsHandler(
	    [this](std::shared_ptr<const RsEvent> event) {
		    handleFriendListEvent(event);
	    },
	    mFriendEventHandlerId, RsEventType::FRIEND_LIST);

	/* Load persistent state and keyring peers */
	loadStoredRequests();
}

FriendRequestsDialog::~FriendRequestsDialog()
{
	/* Disconnect before mItemMap dies: child items are destroyed by the
	 * QWidget base destructor, after member destruction, and must not
	 * call back into a half-destroyed dialog. */
	for (FeedItem *item : mItemMap.keys())
		disconnect(item, SIGNAL(destroyed(QObject*)), this, SLOT(onItemDestroyed(QObject*)));
	mItemMap.clear();

	rsEvents->unregisterEventsHandler(mAuthEventHandlerId);
	rsEvents->unregisterEventsHandler(mFriendEventHandlerId);
}

bool FriendRequestsDialog::isRejected(const AttemptEntry &entry) const
{
	if (!isNullIdString(entry.pgpId) && mRejectedPeers.contains(entry.pgpId))
		return true;
	if (!isNullIdString(entry.sslId) && mRejectedPeers.contains(entry.sslId))
		return true;
	return false;
}

void FriendRequestsDialog::rememberRejected(const AttemptEntry &entry)
{
	if (!isNullIdString(entry.pgpId))
		mRejectedPeers.insert(entry.pgpId);
	if (!isNullIdString(entry.sslId))
		mRejectedPeers.insert(entry.sslId);
}

void FriendRequestsDialog::forgetRejected(const AttemptEntry &entry)
{
	if (!isNullIdString(entry.pgpId))
		mRejectedPeers.remove(entry.pgpId);
	if (!isNullIdString(entry.sslId))
		mRejectedPeers.remove(entry.sslId);
}

bool FriendRequestsDialog::shouldIgnoreRequest(const AttemptEntry &entry) const
{
	/* Without rsPeers we cannot tell; keep the entry and let a later
	 * friend-list event purge it instead of silently discarding it. */
	if (!rsPeers)
		return false;

	RsPgpId pgpId(entry.pgpId.toStdString());
	RsPeerId sslId(entry.sslId.toStdString());

	if (!entry.pgpId.isEmpty())
	{
		if (pgpId == rsPeers->getGPGOwnId() || rsPeers->isPgpFriend(pgpId))
			return true;

		RsPeerDetails gpgDetails;
		if (rsPeers->getGPGDetails(pgpId, gpgDetails) && gpgDetails.accept_connection)
			return true;

		/* An ssl-only acceptance does not make this a pgp friend, so
		 * also check the ssl locations associated with this pgp id. */
		std::list<RsPeerId> sslIds;
		if (rsPeers->getAssociatedSSLIds(pgpId, sslIds))
		{
			for (const RsPeerId &assocSslId : sslIds)
				if (rsPeers->isFriend(assocSslId) || rsPeers->isSslOnlyFriend(assocSslId))
					return true;
		}
	}

	if (!entry.sslId.isEmpty())
	{
		if (sslId == rsPeers->getOwnId() || rsPeers->isFriend(sslId) ||
		    rsPeers->isSslOnlyFriend(sslId))
			return true;

		std::list<RsPeerId> ownSslIds;
		if (rsPeers->getAssociatedSSLIds(rsPeers->getGPGOwnId(), ownSslIds))
		{
			for (const RsPeerId &ownSslId : ownSslIds)
				if (sslId == ownSslId)
					return true;
		}

		RsPeerDetails sslDetails;
		if (rsPeers->getPeerDetails(sslId, sslDetails))
		{
			if (sslDetails.id == rsPeers->getOwnId() ||
			    sslDetails.gpg_id == rsPeers->getGPGOwnId() ||
			    sslDetails.accept_connection ||
			    sslDetails.skip_pgp_signature_validation)
				return true;
		}
	}

	return false;
}

void FriendRequestsDialog::loadStoredRequests()
{
	Settings->beginGroup("FriendRequests");
	QStringList rejected = Settings->value("Rejected").toStringList();
	QString storedJson = Settings->value("StoredAttemptsJson").toString();
	QVariantList legacyList;
	if (storedJson.isEmpty())
		legacyList = Settings->value("StoredAttempts").toList(); /* pre-JSON format */
	Settings->endGroup();

	bool changedRejected = false;
	for (const QString &s : rejected)
	{
		if (isNullIdString(s))
		{
			changedRejected = true; /* drop poisoned all-zero ids from older builds */
			continue;
		}
		mRejectedPeers.insert(s);
	}

	QList<AttemptEntry> storedEntries;
	QJsonParseError parseError;
	QJsonDocument doc = QJsonDocument::fromJson(storedJson.toUtf8(), &parseError);
	if (!storedJson.isEmpty() && parseError.error == QJsonParseError::NoError && doc.isArray())
	{
		for (const QJsonValue &v : doc.array())
		{
			QJsonObject map = v.toObject();
			AttemptEntry entry;
			entry.pgpId = normalizeIdString(map["pgpId"].toString());
			entry.sslId = normalizeIdString(map["sslId"].toString());
			entry.sslCn = map["sslCn"].toString();
			entry.locator = map["locator"].toString();
			entry.timestamp = static_cast<qint64>(map["timestamp"].toDouble());
			storedEntries.append(entry);
		}
	}
	else
	{
		for (const QVariant &v : legacyList)
		{
			QVariantMap map = v.toMap();
			AttemptEntry entry;
			entry.pgpId = normalizeIdString(map["pgpId"].toString());
			entry.sslId = normalizeIdString(map["sslId"].toString());
			entry.sslCn = map["sslCn"].toString();
			entry.locator = map["locator"].toString();
			entry.timestamp = map["timestamp"].toLongLong();
			storedEntries.append(entry);
		}
		if (!storedJson.isEmpty())
			/* Unparsable JSON and no legacy data: entries are lost, but
			 * the next live event repopulates them. */
			storedEntries.clear();
	}

	bool changedStored = false;
	for (AttemptEntry entry : storedEntries)
	{
		/* Drop garbage entries (e.g. all-zero ids from older builds) */
		if (!hasAnyId(entry))
		{
			changedStored = true;
			continue;
		}

		/* Ignore if rejected */
		if (isRejected(entry))
		{
			changedStored = true;
			continue;
		}

		/* Ignore own locations and accepted peers that became stale while stored */
		if (shouldIgnoreRequest(entry))
		{
			changedStored = true;
			continue;
		}

		/* Ensure no duplicates, merging ids learned by a later entry */
		int idx = mStoredAttempts.indexOf(entry);
		if (idx < 0)
		{
			mStoredAttempts.append(entry);
			addSecurityItem(entry);
		}
		else
		{
			mergeAttempt(mStoredAttempts[idx], entry);
			changedStored = true;
		}
	}

	/* Scan PGP keyring for non-friend peers who have signed us */
	if (rsPeers)
	{
		std::list<RsPgpId> pgpIds;
		rsPeers->getGPGAllList(pgpIds);

		bool addedNew = false;
		for (const RsPgpId &pgpId : pgpIds)
		{
			RsPeerDetails details;
			if (!rsPeers->getGPGDetails(pgpId, details))
				continue;

			if (pgpId == rsPeers->getGPGOwnId() || !details.hasSignedMe ||
			    details.accept_connection)
				continue;

			AttemptEntry entry;
			entry.pgpId = idToString(pgpId);
			entry.sslCn = QString::fromUtf8(details.name.c_str());
			entry.timestamp = QDateTime::currentDateTime().toMSecsSinceEpoch();

			std::list<RsPeerId> sslIds;
			if (rsPeers->getAssociatedSSLIds(pgpId, sslIds) && !sslIds.empty())
				entry.sslId = idToString(sslIds.front());

			if (!hasAnyId(entry) || isRejected(entry) || shouldIgnoreRequest(entry))
				continue;

			int idx = mStoredAttempts.indexOf(entry);
			if (idx < 0)
			{
				mStoredAttempts.append(entry);
				addSecurityItem(entry);
				addedNew = true;
			}
			else
			{
				mergeAttempt(mStoredAttempts[idx], entry);
				addedNew = true;
			}
		}

		if (addedNew || changedStored)
			saveStoredRequests();
	}
	else if (changedStored)
		saveStoredRequests();

	if (changedRejected)
		saveRejectedPeers();

	updateCount();
}

void FriendRequestsDialog::saveStoredRequests()
{
	/* Stored as a JSON string: a QVariantList<QVariantMap> would be an
	 * opaque binary blob in the settings file, fragile across Qt5/Qt6. */
	QJsonArray array;
	for (const AttemptEntry &entry : mStoredAttempts)
	{
		QJsonObject map;
		map["pgpId"] = entry.pgpId;
		map["sslId"] = entry.sslId;
		map["sslCn"] = entry.sslCn;
		map["locator"] = entry.locator;
		map["timestamp"] = static_cast<double>(entry.timestamp);
		array.append(map);
	}

	Settings->beginGroup("FriendRequests");
	Settings->setValue("StoredAttemptsJson",
	    QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact)));
	Settings->remove("StoredAttempts"); /* legacy blob, migrated on load */
	Settings->endGroup();
}

void FriendRequestsDialog::saveRejectedPeers()
{
	Settings->beginGroup("FriendRequests");
	Settings->setValue("Rejected", QStringList(mRejectedPeers.values()));
	Settings->endGroup();
}

void FriendRequestsDialog::handleAuthSslEvent(std::shared_ptr<const RsEvent> event)
{
	RsQThreadUtils::postToObject([=]()
	{
		const RsAuthSslConnectionAutenticationEvent *pe =
		    dynamic_cast<const RsAuthSslConnectionAutenticationEvent *>(event.get());

		if (!pe || pe->mErrorCode != RsAuthSslError::NOT_A_FRIEND)
			return;

		AttemptEntry entry;
		entry.pgpId = idToString(pe->mPgpId);
		entry.sslId = idToString(pe->mSslId);
		entry.sslCn = QString::fromUtf8(pe->mSslCn.c_str());
		entry.locator = QString::fromStdString(pe->mLocator.toString());
		entry.timestamp = QDateTime::currentDateTime().toMSecsSinceEpoch();

		if (!hasAnyId(entry) || isRejected(entry) || shouldIgnoreRequest(entry))
			return;

		int idx = mStoredAttempts.indexOf(entry);
		if (idx >= 0)
		{
			/* Merge into the stored entry and its widget/map copy */
			mergeAttempt(mStoredAttempts[idx], entry);

			for (auto it = mItemMap.begin(); it != mItemMap.end(); ++it)
			{
				if (it.value() == mStoredAttempts[idx])
				{
					it.value() = mStoredAttempts[idx];
					QDateTime dt = QDateTime::fromMSecsSinceEpoch(mStoredAttempts[idx].timestamp);
					mFeedWidget->setSort(it.key(), FEED_TREEWIDGET_SORTROLE, dt);
					break;
				}
			}

			saveStoredRequests();
		}
		else
		{
			mStoredAttempts.append(entry);
			saveStoredRequests();
			addSecurityItem(entry);
			updateCount();
		}
	}, this);
}

void FriendRequestsDialog::handleFriendListEvent(std::shared_ptr<const RsEvent> event)
{
	RsQThreadUtils::postToObject([=]()
	{
		auto fe = dynamic_cast<const RsFriendListEvent *>(event.get());
		if (!fe || !rsPeers)
			return;

		bool changed = false;
		bool rejectedChanged = false;
		QList<FeedItem *> itemsToRemove;

		/* Prune accepted peers from the stored list (source of truth),
		 * and un-reject them so a later unfriend can be seen again. */
		for (int i = mStoredAttempts.size() - 1; i >= 0; --i)
		{
			const AttemptEntry &entry = mStoredAttempts[i];
			if (shouldIgnoreRequest(entry))
			{
				for (auto it = mItemMap.begin(); it != mItemMap.end(); ++it)
					if (it.value() == entry)
						itemsToRemove.append(it.key());

				forgetRejected(entry);
				rejectedChanged = true;
				mStoredAttempts.removeAt(i);
				changed = true;
			}
		}

		for (FeedItem *item : itemsToRemove)
		{
			mFeedWidget->removeFeedItem(item);
			delete item; /* close() only hides embedded items, leaking them */
		}

		if (changed)
		{
			saveStoredRequests();
			updateCount();
		}
		if (rejectedChanged)
			saveRejectedPeers();
	}, this);
}

void FriendRequestsDialog::addSecurityItem(const AttemptEntry &entry)
{
	RsPgpId gpgId(entry.pgpId.toStdString());
	RsPeerId sslId(entry.sslId.toStdString());

	SecurityItem *item = new SecurityItem(
	    this, FRIENDREQUESTS_FEEDID, gpgId, sslId, entry.sslCn.toStdString(),
	    entry.locator.toStdString(),
	    RsFeedTypeFlags::RS_FEED_ITEM_SEC_CONNECT_ATTEMPT, false);

	item->setAttribute(Qt::WA_DeleteOnClose, true);
	connect(item, SIGNAL(destroyed(QObject*)), this, SLOT(onItemDestroyed(QObject*)));

	mItemMap.insert(item, entry);

	QDateTime dt = QDateTime::fromMSecsSinceEpoch(entry.timestamp);
	mFeedWidget->addFeedItem(item, FEED_TREEWIDGET_SORTROLE, dt);
}

void FriendRequestsDialog::onItemDestroyed(QObject *obj)
{
	mItemMap.remove(static_cast<FeedItem *>(obj));
}

void FriendRequestsDialog::clearAll()
{
	if (mStoredAttempts.isEmpty())
		return;

	if (QMessageBox::question(this, tr("Friend Requests"),
	        tr("Remove all friend requests?\n\nThese peers will be ignored in future unless you add them from the Keyring."),
	        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	for (const AttemptEntry &entry : mStoredAttempts)
		rememberRejected(entry);
	saveRejectedPeers();

	mStoredAttempts.clear();
	saveStoredRequests();

	/* RSFeedWidget::clear() only clears tree items, not the item
	 * widgets: remove and delete them explicitly (onItemDestroyed
	 * keeps mItemMap in sync). */
	for (FeedItem *item : mItemMap.keys())
	{
		mFeedWidget->removeFeedItem(item);
		delete item;
	}
	mItemMap.clear();

	mFeedWidget->clear();
	updateCount();
}

int FriendRequestsDialog::pendingRequestCount() const
{
	return mFeedWidget->feedItemCount();
}

void FriendRequestsDialog::updateCount()
{
	int count = mFeedWidget->feedItemCount();
	if (mClearAllButton)
		mClearAllButton->setEnabled(count > 0);
	emit requestCountChanged(count);
}

/* FeedHolder Interface Implementation */

QScrollArea *FriendRequestsDialog::getScrollArea()
{
	return nullptr;
}

void FriendRequestsDialog::deleteFeedItem(FeedItem *item, uint32_t /*type*/)
{
	if (!item)
		return;

	if (mItemMap.contains(item))
	{
		AttemptEntry entry = mItemMap.value(item);
		rememberRejected(entry);
		saveRejectedPeers();

		int idx = mStoredAttempts.indexOf(entry);
		if (idx >= 0)
			mStoredAttempts.removeAt(idx);
		saveStoredRequests();
	}

	mFeedWidget->removeFeedItem(item);
	delete item; /* close() only hides embedded items, leaking them */
	updateCount();
}

void FriendRequestsDialog::openChat(const RsPeerId &peerId)
{
	ChatDialog::chatFriend(ChatId(peerId));
}

void FriendRequestsDialog::openComments(uint32_t /*type*/, const RsGxsGroupId &/*groupId*/, const QVector<RsGxsMessageId> &/*msg_versions*/, const RsGxsMessageId &/*msgId*/, const QString &/*title*/)
{
	/* Not applicable for friend requests */
}

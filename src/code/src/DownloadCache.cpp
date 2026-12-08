#include "present/code/DownloadCache.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>

#include <utility>

namespace present::code
{
	DownloadCache::DownloadCache(QString folder, QObject* parent)
		: QObject(parent)
		, m_folder(std::move(folder))
	{
	}

	DownloadCache::~DownloadCache() = default;

	QString DownloadCache::fileNameFor(QUrl const& location)
	{
		QByteArray const hash =
			QCryptographicHash::hash(location.toEncoded(), QCryptographicHash::Sha1).toHex().left(12);
		QString name = QFileInfo(location.path()).fileName();
		// Keep a name any file system takes.
		static QString const unsafe = QStringLiteral("<>:\"/\\|?*");
		for (QChar& c : name)
		{
			if (c < u' ' || unsafe.contains(c))
			{
				c = u'_';
			}
		}
		return name.isEmpty() ? QString::fromLatin1(hash) : QString::fromLatin1(hash) + u'-' + name;
	}

	QUrl DownloadCache::localFile(QUrl const& location)
	{
		if (location.isEmpty() || location.isLocalFile() || location.scheme() == u"qrc")
		{
			return location;
		}
		if (location.scheme() != u"http" && location.scheme() != u"https")
		{
			m_errors.insert(location, tr("Can't fetch %1").arg(location.toDisplayString()));
			return {};
		}
		QString const path = QDir(m_folder).filePath(fileNameFor(location));
		if (QFileInfo::exists(path))
		{
			return QUrl::fromLocalFile(path);
		}
		if (!m_downloading.contains(location) && !m_errors.contains(location))
		{
			download(location, path);
		}
		return {};
	}

	QString DownloadCache::error(QUrl const& location) const
	{
		return m_errors.value(location);
	}

	void DownloadCache::download(QUrl const& location, QString const& path)
	{
		if (!m_network)
		{
			m_network = new QNetworkAccessManager(this);
		}
		m_downloading.insert(location);
		QNetworkRequest request(location);
		request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
		QNetworkReply* reply = m_network->get(request);
		connect(
			reply, &QNetworkReply::finished, this,
			[this, reply, location, path]
			{
				reply->deleteLater();
				m_downloading.remove(location);
				if (reply->error() != QNetworkReply::NoError)
				{
					m_errors.insert(
						location, tr("Can't download %1: %2").arg(location.toDisplayString(), reply->errorString()));
				}
				else
				{
					// Written whole or not at all, so a failed run never leaves
					// half a document that a later one takes for the real thing.
					QDir().mkpath(m_folder);
					QSaveFile file(path);
					if (!file.open(QIODevice::WriteOnly) || file.write(reply->readAll()) < 0 || !file.commit())
					{
						m_errors.insert(location, tr("Can't save %1: %2").arg(path, file.errorString()));
					}
				}
				emit finished(location);
			});
	}
} // namespace present::code

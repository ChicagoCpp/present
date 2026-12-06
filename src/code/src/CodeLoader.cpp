#include "present/code/CodeLoader.h"

#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace present::code
{
	namespace
	{
		/// The path QFile can open for `location`, or empty if it isn't local.
		QString localPath(QUrl const& location)
		{
			if (location.isLocalFile())
			{
				return location.toLocalFile();
			}
			if (location.scheme() == u"qrc")
			{
				return u':' + location.path();
			}
			return {};
		}

		QString decode(QByteArray const& bytes)
		{
			// Source files are overwhelmingly UTF-8 (or its ASCII subset).
			QString text = QString::fromUtf8(bytes);
			if (text.startsWith(QChar(0xFEFF)))
			{
				text.remove(0, 1); // byte order mark
			}
			return text;
		}
	} // namespace

	CodeLoader::CodeLoader(QObject* parent)
		: QObject(parent)
	{
		connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &CodeLoader::onFileChanged);
	}

	CodeLoader::~CodeLoader() = default;

	CodeLoader::Result CodeLoader::get(QUrl const& location)
	{
		if (location.isEmpty())
		{
			return {.error = tr("No source given.")};
		}
		auto const known = m_results.constFind(location);
		if (known != m_results.constEnd())
		{
			return *known;
		}
		if (QString const path = localPath(location); !path.isEmpty())
		{
			readLocal(location, path);
		}
		else if (location.scheme() == u"http" || location.scheme() == u"https")
		{
			download(location);
		}
		else
		{
			m_results.insert(
				location, {.error = tr("Can't read code from %1").arg(location.toDisplayString())});
		}
		return m_results.value(location);
	}

	void CodeLoader::readLocal(QUrl const& location, QString const& path)
	{
		QFile file(path);
		Result result;
		if (file.open(QIODevice::ReadOnly))
		{
			result.text = decode(file.readAll());
		}
		else
		{
			result.error = tr("Can't open %1: %2").arg(path, file.errorString());
		}
		m_results.insert(location, result);
		if (!path.startsWith(u':') && !m_watchedPaths.contains(path))
		{
			m_watchedPaths.insert(path, location);
			m_watcher.addPath(path);
		}
	}

	void CodeLoader::download(QUrl const& location)
	{
		if (!m_network)
		{
			m_network = new QNetworkAccessManager(this);
		}
		m_results.insert(location, {.loading = true});
		QNetworkRequest request(location);
		request.setAttribute(
			QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
		QNetworkReply* reply = m_network->get(request);
		connect(
			reply, &QNetworkReply::finished, this,
			[this, reply, location]
			{
				reply->deleteLater();
				Result result;
				if (reply->error() == QNetworkReply::NoError)
				{
					result.text = decode(reply->readAll());
				}
				else
				{
					result.error = tr("Can't download %1: %2")
									   .arg(location.toDisplayString(), reply->errorString());
				}
				m_results.insert(location, result);
				emit changed(location);
			});
	}

	void CodeLoader::onFileChanged(QString const& path)
	{
		QUrl const location = m_watchedPaths.value(path);
		if (location.isEmpty())
		{
			return;
		}
		readLocal(location, path);
		// Editors often save by replacing the file, which ends the watch.
		if (!m_watcher.files().contains(path) && QFile::exists(path))
		{
			m_watcher.addPath(path);
		}
		emit changed(location);
	}
} // namespace present::code

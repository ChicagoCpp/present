#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;

namespace present::code
{
	/// Fetches the text of source files for code listings, and keeps it.
	///
	/// Local files (file:, or qrc:) are read at once and watched: when you edit
	/// one, every listing showing it updates. http(s) URLs are downloaded in the
	/// background; they need no sign-in for now.
	class CodeLoader : public QObject
	{
		Q_OBJECT

	public:
		struct Result
		{
			QString text;
			QString error;		  ///< why it couldn't be read; empty if fine
			bool loading = false; ///< a download is under way
		};

		explicit CodeLoader(QObject* parent = nullptr);
		~CodeLoader() override;

		/// What is known of `location` now, starting to load it if it's new.
		/// changed() follows when that changes.
		Result get(QUrl const& location);

	signals:
		void changed(QUrl const& location);

	private:
		void readLocal(QUrl const& location, QString const& path);
		void download(QUrl const& location);
		void onFileChanged(QString const& path);

		QHash<QUrl, Result> m_results;
		QHash<QString, QUrl> m_watchedPaths; ///< local path -> the URL it was asked for as
		QFileSystemWatcher m_watcher;
		QNetworkAccessManager* m_network = nullptr; ///< created on first download
	};
} // namespace present::code

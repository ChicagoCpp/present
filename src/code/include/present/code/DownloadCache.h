#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;

namespace present::code
{
	/// Local copies of documents a slide shows from the web (a PDF from a
	/// URL), for viewers that read only local files.
	///
	/// A URL is downloaded once into `folder` and kept there between runs,
	/// so a deck shown again, even offline at a venue, has it at once. Local
	/// files and qrc: resources need no copy and pass straight through.
	/// One cache serves both QML engines (the editor canvas and the show),
	/// so each document downloads once.
	class DownloadCache : public QObject
	{
		Q_OBJECT

	public:
		/// `folder`: where copies go (created when needed), e.g.
		/// QStandardPaths::CacheLocation + "/downloads".
		explicit DownloadCache(QString folder, QObject* parent = nullptr);
		~DownloadCache() override;

		/// The local file for `location` (a file: or qrc: URL), or an empty URL
		/// while it downloads or if it failed (see error()). Starts the
		/// download the first time a URL is asked for; finished() follows.
		Q_INVOKABLE QUrl localFile(QUrl const& location);
		/// Why `location` couldn't be fetched; empty if it was, or still might be.
		Q_INVOKABLE QString error(QUrl const& location) const;

		/// The file name a copy of `location` is kept under: the URL's own
		/// file name, after a short hash of the whole URL so two papers
		/// called "index.pdf" don't collide, e.g. "3f2a9c1e0b7d-p2971r3.pdf".
		static QString fileNameFor(QUrl const& location);

	signals:
		/// `location`'s download ended, well or not: ask localFile() again.
		void finished(QUrl const& location);

	private:
		void download(QUrl const& location, QString const& path);

		QString m_folder;
		QHash<QUrl, QString> m_errors;
		QSet<QUrl> m_downloading;
		QNetworkAccessManager* m_network = nullptr; ///< created on first download
	};
} // namespace present::code

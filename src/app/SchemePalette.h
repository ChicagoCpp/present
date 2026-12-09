#pragma once

#include "present/core/SchemeBridge.h"
#include "present/core/SchemeProcess.h"

#include <QDialog>
#include <QString>

class QDialogButtonBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace present::app
{
	/// Options > Run Scheme Code (Cmd/Ctrl+Shift+P): a command palette for
	/// Scheme. Type an expression or a few forms, press Return (or Run), and
	/// read what it prints and returns below it.
	///
	/// It runs in the build's Scheme worker, which has CHICKEN built in (see
	/// present/core/SchemeProcess.h and src/scheme/). The worker stays up with
	/// the dialog, so a definition made by one entry is there for the next;
	/// closing the palette ends that session, since a deck has no use for one
	/// afterwards.
	///
	/// One entry at a time: while it runs, Run becomes Interrupt, and moves on
	/// to the next entry when the code stops.
	class SchemePalette : public QDialog
	{
		Q_OBJECT

	public:
		explicit SchemePalette(QWidget* parent = nullptr);

		/// The deck the palette's `present-...` procedures act on.
		void setBridge(core::SchemeBridge* bridge);

		/// The entry's text, with the selection when there is one (so a
		/// part of a long sketch can be rerun).
		QString code() const;
		void setCode(QString const& code);

	protected:
		/// Keeps the session (the worker process) from lingering.
		void closeEvent(QCloseEvent* event) override;

	private:
		void run();
		void interrupt();
		void showResult(core::SchemeResult const& result);
		/// Turns Run into Interrupt while a request is out (and the other way).
		void setRunning(bool running);
		void appendEntry(QString const& code);
		void giveCodeFocus();

		QPlainTextEdit* m_code;
		QPlainTextEdit* m_output;
		QPushButton* m_run;
		QLabel* m_status;
		core::SchemeProcess m_scheme;
		core::SchemeBridge* m_bridge = nullptr;
	};
} // namespace present::app

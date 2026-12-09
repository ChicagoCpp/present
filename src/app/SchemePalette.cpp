#include "SchemePalette.h"

#include "present/core/SchemeBridge.h"

#include <QCloseEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QVBoxLayout>

namespace present::app
{
	namespace
	{
		/// Reads an entry written like a terminal REPL's input back into the
		/// output: one "> line" per line of it, as a REPL shows what was typed.
		QString quotedEntry(QString const& code)
		{
			QStringList lines;
			for (QString const& line : code.split(u'\n'))
			{
				lines << QStringLiteral("> ") + line;
			}
			return lines.join(u'\n');
		}
	} // namespace

	SchemePalette::SchemePalette(QWidget* parent)
		: QDialog(parent)
		, m_code(new QPlainTextEdit)
		, m_output(new QPlainTextEdit)
		, m_run(new QPushButton(tr("Run")))
		, m_status(new QLabel)
	{
		setWindowTitle(tr("Scheme"));
		setObjectName(QStringLiteral("schemePalette"));
		resize(760, 520);

		QFont const fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
		m_code->setFont(fixed);
		m_code->setTabStopDistance(m_code->fontMetrics().horizontalAdvance(u' ') * 2);
		m_code->setPlaceholderText(tr("(+ 1 2)\n(define (square n) (* n n))  (square 12)"));
		m_code->setToolTip(tr("One or more Scheme forms. Return runs them; Ctrl+Return starts a new line."));

		m_output->setFont(fixed);
		m_output->setReadOnly(true);
		m_output->setPlaceholderText(tr("Output and errors appear here."));

		m_run->setDefault(true);
		m_run->setAutoDefault(true);
		auto* interrupt = new QPushButton(tr("Interrupt"));
		auto* clear = new QPushButton(tr("Clear Output"));
		auto* close = new QPushButton(tr("Close"));
		close->setAutoDefault(false);
		interrupt->setAutoDefault(false);
		clear->setAutoDefault(false);

		auto* buttons = new QHBoxLayout;
		buttons->addWidget(m_run);
		buttons->addWidget(interrupt);
		buttons->addWidget(clear);
		buttons->addStretch(1);
		buttons->addWidget(m_status, 1);
		buttons->addWidget(close);

		auto* layout = new QVBoxLayout(this);
		layout->addWidget(m_code, 2);
		layout->addWidget(m_output, 3);
		layout->addLayout(buttons);

		connect(m_run, &QPushButton::clicked, this, &SchemePalette::run);
		connect(interrupt, &QPushButton::clicked, this, &SchemePalette::interrupt);
		connect(clear, &QPushButton::clicked, m_output, &QPlainTextEdit::clear);
		connect(close, &QPushButton::clicked, this, &QDialog::close);
		// Esc closes, as in a palette; Ctrl+C interrupts, as in a terminal
		// REPL, while code is running.
		auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
		escape->setContext(Qt::WindowShortcut);
		connect(escape, &QShortcut::activated, this, &QDialog::close);
		auto* stop = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_C), this);
		stop->setContext(Qt::WindowShortcut);
		connect(stop, &QShortcut::activated, this, &SchemePalette::interrupt);

		// The worker is started once, here, so its banner (the CHICKEN
		// version) can be shown before the first entry: a missing or broken
		// CHICKEN says so straight away rather than after the first Run.
		QString error;
		if (m_scheme.start(&error))
		{
			m_status->setText(m_scheme.version());
		}
		else
		{
			m_status->setText(tr("Scheme isn't available"));
			m_run->setEnabled(false);
			// Say why, rather than leaving a bare "not available": the paths in
			// it are what's needed to fix an install.
			m_output->appendPlainText(error);
			m_output->appendPlainText(
				tr("Worker looked for: %1").arg(core::SchemeProcess::workerPath()));
		}
		connect(
			&m_scheme, &core::SchemeProcess::failed, this,
			[this](QString const& message)
			{
				m_output->appendPlainText(QStringLiteral(";; ") + message);
				m_status->setText(tr("Restarted"));
			});

		// The deck's procedures (present-slide-background-color!, ...): the
		// worker reports a call and this makes it. Only the ones listed are
		// reachable, so a Scheme entry can't touch anything else.
		m_scheme.setDeckCallHandler(
			[this](QString const& procedure, QString const& argument) -> QString
			{
				if (!m_bridge)
				{
					return tr("present: there is no deck open");
				}
				if (procedure == QStringLiteral("present-slide-background-color!"))
				{
					return m_bridge->setSlideBackgroundColor(argument)
							   ? QString() // success: the call's value is #t in effect
							   : tr("present: not a colour: %1").arg(argument);
				}
				if (procedure == QStringLiteral("present-slide-background-color"))
				{
					return m_bridge->slideBackgroundColor();
				}
				return tr("present: no such procedure: %1").arg(procedure);
			});

		giveCodeFocus();
	}

	void SchemePalette::setBridge(core::SchemeBridge* bridge)
	{
		m_bridge = bridge;
	}

	void SchemePalette::closeEvent(QCloseEvent* event)
	{
		m_scheme.stop();
		QDialog::closeEvent(event);
	}

	QString SchemePalette::code() const
	{
		// The selection, when there is one: rerunning a part of a sketch.
		QTextCursor const cursor = m_code->textCursor();
		if (cursor.hasSelection())
		{
			return cursor.selectedText().replace(QChar::ParagraphSeparator, u'\n');
		}
		return m_code->toPlainText();
	}

	void SchemePalette::setCode(QString const& code)
	{
		m_code->setPlainText(code);

		giveCodeFocus();
	}

	void SchemePalette::giveCodeFocus()
	{
		m_code->setFocus();
		QTextCursor cursor = m_code->textCursor();
		cursor.movePosition(QTextCursor::End);
		m_code->setTextCursor(cursor);
	}

	void SchemePalette::run()
	{
		if (m_run->text() == tr("Interrupt"))
		{
			return; // Run is Interrupt while a request is out
		}
		QString const source = code();
		if (source.trimmed().isEmpty())
		{
			giveCodeFocus();
			return;
		}
		appendEntry(source);
		setRunning(true);
		m_scheme.evaluate(
			source,
			[this](core::SchemeResult const& result)
			{
				setRunning(false);
				showResult(result);
			});
	}

	void SchemePalette::interrupt()
	{
		if (m_run->text() != tr("Interrupt"))
		{
			return;
		}
		m_scheme.interrupt();
	}

	void SchemePalette::setRunning(bool running)
	{
		m_run->setText(running ? tr("Interrupt") : tr("Run"));
		m_run->setDefault(!running);
		m_status->setText(running ? tr("Running…") : m_scheme.version());
	}

	void SchemePalette::appendEntry(QString const& source)
	{
		if (!m_output->document()->isEmpty())
		{
			m_output->appendPlainText(QString());
		}
		m_output->appendPlainText(quotedEntry(source));
	}

	void SchemePalette::showResult(core::SchemeResult const& result)
	{
		if (!result.error.isEmpty())
		{
			m_output->appendPlainText(result.error);
			m_status->setText(tr("Error"));
		}
		else if (result.hasValue)
		{
			m_output->appendPlainText(QStringLiteral("; => ") + result.value);
			m_status->setText(m_scheme.version());
		}
		else
		{
			// A define, a display: nothing to show, as at a REPL's prompt.
			m_output->appendPlainText(QStringLiteral(";"));
		}
		// Keep the newest output in view, and the caret in the code.
		m_output->verticalScrollBar()->setValue(m_output->verticalScrollBar()->maximum());

		giveCodeFocus();
	}
} // namespace present::app

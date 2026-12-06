#include "MainWindow.h"
#include "present/core/Presentation.h"
#include "present/core/ScreenCapture.h"
#include "present/code/CodeListingModel.h"
#include "present/core/Slide.h"

#include <QApplication>
#include <QUrl>
#include <QtQml/qqml.h>

namespace
{
	void addRobsPresentation(present::core::Presentation& deck)
	{
		// Title
		deck.appendSlide(
			{
				.title = QStringLiteral("Presenter's Present"),
				.subtitle = QStringLiteral("Presently Presenting Presentation Program, present, In C++"),
			 	.notes = QStringLiteral("")
			}
		);
		// Motivation
		// Created slide-ware several times over the years
		// Running these sessions, I toil over how to accomodate the myriad setups people have, when nothing integrates as I need it to.
		// People are often asking for projects they can help out in to build their resumes, learn some new tricks, etc.
		// Was at CppCon, noticing how naive slides can be
		// It's embarassing that software developers struggle with software meant to share ideas
		deck.appendSlide(
			{
				.entranceTransition = {},
				.title = QStringLiteral("Screen Capture"),
				.subtitle = QStringLiteral(""),
			 	.body = QStringLiteral(""),
			 	.notes = QStringLiteral("Demonstrating a screen capture widget for embedding other programs or just regions of them"),
				.screenCapture = present::core::ScreenCapture{ .bounds={.1,.1,.8,.8}}
			}
		);
		deck.appendSlide(
			{
				.title = QStringLiteral("Video"),
				.notes = QStringLiteral("Demonstrating an embedded video; click it, or press K/P in the show, to play"),
				.video = present::core::Video{
					.location = QUrl::fromLocalFile(
						QStringLiteral(PRESENT_ASSETS_DIR "/AI-Accelerated Model-Driven Development.mp4")),
					.bounds = {.x = 0.1, .y = 0.1, .width = 0.8, .height = 0.8},
				}
			}
		);
		// Two listings whose steps interleave: "next" highlights Steps.h (1), then
		// usage.cpp (2), then Steps.h again (3) before moving to the next slide.
		deck.appendSlide(
			{
				.title = QStringLiteral("Code Walkthrough"),
				.notes = QStringLiteral(
					"Next/previous step through the highlights before changing slides. "
					"Click a grey bar to show the lines it hides.\n"
					"[1] stateAt(): each element picks its latest state at or before the step.\n"
					"[2] Meanwhile the other listing moves on, and Steps.h keeps its highlight.\n"
					"[3] The search itself; usage.cpp clears its highlight."),
				.code = {
					present::core::SourceCode{
						.location = QUrl::fromLocalFile(
							QStringLiteral(PRESENT_SOURCE_DIR "/src/core/include/present/core/Steps.h")),
						.bounds = {.x = 0.03, .y = 0.24, .width = 0.55, .height = 0.72},
						.highlights = present::core::highlights(u"1: 23-24 | 3: 27-34"),
						.hidden = present::core::lines(u"1-17"),
					},
					present::core::SourceCode{
						.text = QStringLiteral(
							"struct Highlight { int step; Lines lines; };\n"
							"\n"
							"// Short for: highlights(u\"1: 23-24 | 3: 27-34\")\n"
							"std::vector<Highlight> highlights{\n"
							"    {.step = 1, .lines = lines(\"23-24\")},\n"
							"    {.step = 3, .lines = lines(\"27-34\")},\n"
							"};\n"
							"\n"
							"// At step 2 this listing moves on;\n"
							"// the other keeps its step-1 highlight.\n"
							"auto const* shown = stateAt(highlights, 2);\n"),
						.fileName = QStringLiteral("usage.cpp"),
						.bounds = {.x = 0.6, .y = 0.24, .width = 0.37, .height = 0.5},
						.highlights = present::core::highlights(u"2: 9-11 | 3: none"),
						.showLineNumbers = false,
					},
				},
			}
		);
		// Processing pipeline
		// Audio composition
		// Screen grabbing
		// Plugins
		// 
	}
} // namespace

int main(int argc, char* argv[])
{
	QApplication app(argc, argv);
	QApplication::setApplicationName(QStringLiteral("present"));
	QApplication::setOrganizationName(QStringLiteral("ChicagoCpp")); // QSettings location
	QApplication::setApplicationVersion(QStringLiteral(PRESENT_VERSION));
	// Used by CodeView.qml (import Present.Code).
	qmlRegisterType<present::code::CodeListingModel>("Present.Code", 1, 0, "CodeListingModel");

	present::core::Presentation deck;
	addRobsPresentation(deck);

	present::app::MainWindow window(&deck);
	window.resize(1280, 800);
	window.show();
	return QApplication::exec();
}

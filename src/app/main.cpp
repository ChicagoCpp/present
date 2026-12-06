#include "MainWindow.h"
#include "present/core/Presentation.h"
#include "present/core/ScreenCapture.h"
#include "present/core/Slide.h"

#include <QApplication>
#include <QUrl>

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

	present::core::Presentation deck;
	addRobsPresentation(deck);

	present::app::MainWindow window(&deck);
	window.resize(1280, 800);
	window.show();
	return QApplication::exec();
}

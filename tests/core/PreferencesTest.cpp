// User preferences: remembered devices (and finding them again), levels,
// window state. Each test uses a settings file of its own, never the user's.
#include "present/core/Preferences.h"

#include <QSettings>
#include <QTemporaryDir>

#include <gtest/gtest.h>

using namespace present::core;

namespace {

class PreferencesTest : public ::testing::Test {
protected:
    QTemporaryDir dir;
    QSettings settings{dir.filePath("present.ini"), QSettings::IniFormat};
    Preferences preferences{settings};
};

} // namespace

TEST(PreferredDevice, FoundByIdElseByAnUnambiguousName) {
    const QList<AvailableDevice> available{
        {.id = "mic-1", .name = "Microphone (Logi C615 HD WebCam)"},
        {.id = "mic-2", .name = "Headset Microphone (Corsair)"},
        {.id = "mic-3", .name = "Microphone (Realtek(R) Audio)"},
    };
    EXPECT_EQ(findPreferredDevice(available, {.id = "mic-2", .name = "anything"}), 1);
    EXPECT_EQ(findPreferredDevice(available, {.id = "old-id", .name = "Headset Microphone (Corsair)"}), 1)
        << "another USB port: a new ID, the same name";
    EXPECT_EQ(findPreferredDevice(available, {.id = "gone", .name = "Yeti"}), -1) << "unplugged";
    EXPECT_EQ(findPreferredDevice(available, {}), -1) << "\"none\" matches no device";

    const QList<AvailableDevice> twins{{.id = "a", .name = "USB Headset"}, {.id = "b", .name = "USB Headset"}};
    EXPECT_EQ(findPreferredDevice(twins, {.id = "c", .name = "USB Headset"}), -1)
        << "two of the same: don't guess";
    EXPECT_EQ(findPreferredDevice(twins, {.id = "b", .name = "USB Headset"}), 1) << "the ID still decides";
}

TEST_F(PreferencesTest, DevicesAreUnsetUntilPicked) {
    EXPECT_FALSE(preferences.microphone().has_value());
    EXPECT_FALSE(preferences.audioOutput().has_value());
}

TEST_F(PreferencesTest, RemembersDevicesAndAChoiceOfNone) {
    preferences.setMicrophone({.id = "mic-2", .name = "Headset Microphone (Corsair)"});
    preferences.setAudioOutput({.id = "cable", .name = "CABLE In 16ch"});
    settings.sync();

    QSettings reopened(settings.fileName(), QSettings::IniFormat);
    const Preferences later(reopened);
    EXPECT_EQ(later.microphone(), (PreferredDevice{.id = "mic-2", .name = "Headset Microphone (Corsair)"}));
    EXPECT_EQ(later.audioOutput(), (PreferredDevice{.id = "cable", .name = "CABLE In 16ch"}));

    preferences.setMicrophone({});
    ASSERT_TRUE(preferences.microphone().has_value()) << "\"none\" is a choice, not \"never picked\"";
    EXPECT_TRUE(preferences.microphone()->isNone());
}

TEST_F(PreferencesTest, ReadsADeviceSavedBeforeNamesWere) {
    settings.setValue("mixer/input", QByteArray("{0.0.1.00000000}.{guid}"));
    EXPECT_EQ(preferences.microphone(), (PreferredDevice{.id = "{0.0.1.00000000}.{guid}", .name = ""}));
}

TEST_F(PreferencesTest, LevelsAndOptionsHaveDefaults) {
    EXPECT_EQ(preferences.micLevel(), 100);
    EXPECT_EQ(preferences.videoLevel(), 100);
    EXPECT_TRUE(preferences.recordShowInput());
    EXPECT_TRUE(preferences.mainWindowGeometry().isEmpty());

    preferences.setMicLevel(140);
    preferences.setVideoLevel(60);
    preferences.setRecordShowInput(false);
    preferences.setMainWindowGeometry("geometry");
    preferences.setMainWindowState("state");
    EXPECT_EQ(preferences.micLevel(), 140);
    EXPECT_EQ(preferences.videoLevel(), 60);
    EXPECT_FALSE(preferences.recordShowInput());
    EXPECT_EQ(preferences.mainWindowGeometry(), "geometry");
    EXPECT_EQ(preferences.mainWindowState(), "state");
}

TEST_F(PreferencesTest, RemembersWhereTheWindowedShowWas) {
    EXPECT_FALSE(preferences.showWindowGeometry().has_value()) << "never run in a window";

    preferences.setShowWindowGeometry(QRect(-1800, 120, 1280, 720)); // a screen left of the main one
    settings.sync();

    QSettings reopened(settings.fileName(), QSettings::IniFormat);
    EXPECT_EQ(Preferences(reopened).showWindowGeometry(), QRect(-1800, 120, 1280, 720));
}

// A program run from its own folder keeps everything there, and its settings
// follow the folder to another drive.
#include "MpTest.h"

#ifdef MP_TEST_HAS_AUDIO

#include "../src/mp_audio/DataFolder.h"
#include "../src/mp_audio/MasterpieceProcessor.h"
#include "../src/mp_jorgan/JOrganImport.h"

using mp::test::Category;

class PortableFolderTest final : public mp::test::Test {
public:
  PortableFolderTest() : Test("functional.settings.portable-folder", Category::Functional) {}

  void run() override {
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("mp-portable-folder");
    dir.deleteRecursively();
    const auto first = dir.getChildFile("First place");
    first.createDirectory();
    const auto previous = mp::dataFolder();
    // The suite gives every test a cache folder of its own; the program's is
    // the one to look at here.
    const auto suiteCache = mp::MasterpieceProcessor::defaultCacheDirectory();
    mp::MasterpieceProcessor::setCacheDirectoryForTests({});

    MP_CHECK(!mp::usePortableFolder(first), "an ordinary install has no data folder beside it");
    MP_CHECK(mp::dataFolder() == previous && mp::portableFolder() == juce::File(), "and keeps to the profile");

    first.getChildFile("Masterpiece-data").createDirectory();
    MP_CHECK(mp::usePortableFolder(first), "the folder beside the program is taken");
    const auto inside = [](const juce::File& f, const juce::File& root) { return f.isAChildOf(root); };
    const auto organ = first.getChildFile("Organs").getChildFile("Small.organ");
    const auto elsewhere = dir.getChildFile("First place too").getChildFile("Other.organ");
    {
      mp::MasterpieceProcessor proc;
      MP_CHECK(inside(proc.globalSettingsFile(), first), "settings inside");
      MP_CHECK(inside(proc.cacheDirectory(), first), "sample cache inside");
      MP_CHECK(inside(proc.organsFolder(), first), "new organs inside");
      MP_CHECK(inside(mp::MasterpieceProcessor::recordingsFolder(), first), "recordings inside");
      MP_CHECK(inside(juce::File(juce::String::fromUTF8(mp::jorganWorkFolder("x.disposition").c_str())), first),
               "jOrgan's files inside");
    }
    const auto settings = first.getChildFile("Masterpiece-data").getChildFile("settings.mpglobal");
    MP_CHECK(mp::writeTextFile(settings, "favourite organ 1 Small | " + organ.getFullPathName() +
                                             "\nfavourite organ 2 Other | " + elsewhere.getFullPathName() + "\n"),
             "settings written");

    const auto second = dir.getChildFile("Second place");
    MP_CHECK(first.copyDirectoryTo(second), "the folder copied to another place");
    MP_CHECK(mp::usePortableFolder(second), "and run from there");
    const auto text = second.getChildFile("Masterpiece-data").getChildFile("settings.mpglobal").loadFileAsString();
    MP_CHECK(text.contains(second.getChildFile("Organs").getChildFile("Small.organ").getFullPathName()),
             "an organ inside is found in the new place");
    MP_CHECK(!text.contains(organ.getFullPathName()), "and no longer in the old one");
    MP_CHECK(text.contains(elsewhere.getFullPathName()), "an organ outside keeps its path");
    MP_CHECK(settings.loadFileAsString().contains(organ.getFullPathName()), "the first copy is as it was");

    mp::MasterpieceProcessor::setCacheDirectoryForTests(suiteCache);
    mp::leavePortableFolder();
    mp::setDataFolder(previous);
    dir.deleteRecursively();
  }
};
static PortableFolderTest g_portableFolder;

#endif  // MP_TEST_HAS_AUDIO

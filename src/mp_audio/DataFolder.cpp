#include "DataFolder.h"

#include "../mp_jorgan/JOrganImport.h"

namespace mp {

namespace {

juce::File& chosen() {
  static juce::File folder;
  return folder;
}

juce::File& portable() {
  static juce::File folder;
  return folder;
}

juce::String withSeparator(const juce::String& folder) {
  const auto sep = juce::File::getSeparatorString();
  return folder.endsWith(sep) ? folder : folder + sep;
}

// The folder the program ran from last time is kept in the data folder. When
// it is another now, the paths into it are rewritten.
void followMove(const juce::File& data, const juce::String& now) {
  const auto kept = data.getChildFile("program-folder.txt");
  const auto before = kept.loadFileAsString().trim();
  if (before == now) return;
  if (before.isNotEmpty()) {
    const auto from = withSeparator(before), to = withSeparator(now);
    auto files = data.getChildFile("organs").findChildFiles(juce::File::findFiles, false, "*.mporgan");
    files.add(data.getChildFile("settings.mpglobal"));
    files.add(data.getChildFile("Portable").getChildFile("index.txt"));
    for (const auto& f : files) {
      if (!f.existsAsFile()) continue;
      const auto text = f.loadFileAsString();
      const auto moved = text.replace(from, to, !juce::File::areFileNamesCaseSensitive());
      // Left for the next start when one cannot be written.
      if (moved != text && !writeTextFile(f, moved)) return;
    }
  }
  writeTextFile(kept, now + "\n");
}

// JUCE renames its temporary file over the target whether or not the write
// into it worked, so a full disk swaps in an empty file. Here the write is
// checked: the stream's status, then the size on the disk.
bool writeThrough(const juce::File& target, const void* data, size_t size) {
  juce::TemporaryFile temp(target, juce::TemporaryFile::useHiddenFile);
  {
    juce::FileOutputStream out(temp.getFile());
    if (!out.openedOk()) return false;
    if (size > 0 && !out.write(data, size)) return false;
    out.flush();
    if (out.getStatus().failed()) return false;
  }
  if (temp.getFile().getSize() != static_cast<juce::int64>(size)) return false;
  return temp.overwriteTargetFileWithTemporary();
}

// JUCE finds the configuration folder in user-dirs.dirs alone, so a Flatpak
// and a native install shared ~/.config/Masterpiece. Flatpak names the
// sandbox's own in XDG_CONFIG_HOME.
juce::File playerFolder() {
  const auto shared =
      juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Masterpiece");
 #if JUCE_LINUX
  if (juce::File("/.flatpak-info").existsAsFile()) {
    const auto configHome = juce::SystemStats::getEnvironmentVariable("XDG_CONFIG_HOME", {});
    if (juce::File::isAbsolutePath(configHome)) return sandboxFolder(juce::File(configHome), shared);
  }
 #endif
  return shared;
}

}  // namespace

juce::File sandboxFolder(const juce::File& configHome, const juce::File& shared) {
  const auto own = configHome.getChildFile("Masterpiece");
  if (own.isDirectory() || !shared.isDirectory()) return own;
  const auto partial = configHome.getChildFile("Masterpiece.part");
  partial.deleteRecursively();
  static const juce::StringArray remade{"cache", "Packaged", "Portable", "masterpiece.log",
                                        "masterpiece.previous.log"};
  bool copied = partial.createDirectory().wasOk();
  for (const auto& item : shared.findChildFiles(juce::File::findFilesAndDirectories, false)) {
    if (!copied) break;
    if (remade.contains(item.getFileName())) continue;
    const auto into = partial.getChildFile(item.getFileName());
    copied = item.isDirectory() ? item.copyDirectoryTo(into) : item.copyFileTo(into);
  }
  if (copied && partial.moveFileTo(own)) return own;
  // A full disk or a folder it cannot write: this start keeps to the shared
  // folder, and the next one tries again.
  partial.deleteRecursively();
  return shared;
}

juce::File dataFolder() {
  if (chosen().getFullPathName().isNotEmpty()) return chosen();
  static const juce::File player = playerFolder();
  return player;
}

void setDataFolder(const juce::File& folder) { chosen() = folder; }

bool usePortableFolder(const juce::File& programFolder) {
  const auto data = programFolder.getChildFile("Masterpiece-data");
  if (!data.isDirectory()) return false;
  portable() = programFolder;
  setDataFolder(data);
  setJorganFolder(data.getChildFile("jOrgan").getFullPathName().toStdString());
  followMove(data, programFolder.getFullPathName());
  return true;
}

void leavePortableFolder() {
  portable() = juce::File();
  setDataFolder({});
  setJorganFolder({});
}

juce::File portableFolder() { return portable(); }

juce::File documentsFolder() {
  return portable() != juce::File() ? portable() : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
}

bool writeTextFile(const juce::File& target, const juce::String& text) {
  juce::MemoryOutputStream bytes;
  bytes.writeText(text, false, false, "\r\n");
  return writeThrough(target, bytes.getData(), bytes.getDataSize());
}

bool writeDataFile(const juce::File& target, const void* data, size_t size) {
  if (size == 0) return target.deleteFile();
  return writeThrough(target, data, size);
}

}  // namespace mp

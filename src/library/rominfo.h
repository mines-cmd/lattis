#pragma once

#include <QString>

// See docs/code/library.md.
struct RomInfo
{
    QString title;
    QString titleId;
    // What a name database is searched by: the product or game code, the disc's serial, a file checksum.
    QString serial;
    QString crc32;
    // The checksum of the whole file when `crc32` skips a header (iNES, a SNES copier's), tried second.
    QString crc32WithHeader;
    // A name the file carries that a database's should replace (a GameCube disc's internal name).
    QString fallbackTitle;
    // IDs some emulators name screenshots by that no database is searched with: a PSP disc's DISC_ID, an N64 cartridge's header name.
    QString discId;
    QString headerName;
    bool fromDatabase = false;

    bool operator==(const RomInfo &) const = default;
};

namespace RomInfoReader {
// Whether any game of this platform carries its name (read(), readFolder()).
bool readsPlatform(const QString &platform);

// Whether read() has a parser for files with this extension on this platform.
bool reads(const QString &platform, const QString &extension);

// What a file says about itself. Empty fields where it says nothing or can't be read.
RomInfo read(const QString &path, const QString &platform);

// A folder game's dump (PS3, PS4, Wii U): its PARAM.SFO, param.json or meta/meta.xml.
RomInfo readFolder(const QString &folder, const QString &platform);

// The program a Wii U dump starts, from `code/cos.xml`; empty when it doesn't say.
QString wiiUProgram(const QString &codeFolder);

// Whether an uppercase Switch title ID is a base game's.
bool isSwitchBaseId(const QString &titleId);
}

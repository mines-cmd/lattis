#include "wininstaller.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace WinInstaller {
namespace {
// Inno's stub is about 1 MB and its header follows at once; NSIS's stub and first header are far smaller.
constexpr qint64 kScanBytes = 4 * 1024 * 1024;

QString baseName(const QString &fileName)
{
    QString name = QFileInfo(fileName).fileName();
    const QString suffix = QFileInfo(name).suffix().toLower();
    if (suffix == QLatin1String("exe") || suffix == QLatin1String("msi"))
        name.chop(suffix.size() + 1);
    return name;
}

bool isNoise(const QString &word)
{
    static const QSet<QString> noise{
        u"setup"_s, u"install"_s, u"installer"_s, u"gog"_s, u"windows"_s, u"win"_s, u"offline"_s};
    return noise.contains(word.toLower());
}

bool isDropped(const QString &word)
{
    static const QRegularExpression version(QStringLiteral(R"(^[vV]?\d+(\.\d+)+[a-zA-Z]?$|^[vV]\d+$)"));
    static const QSet<QString> arch{u"x64"_s, u"x86"_s, u"win64"_s, u"win32"_s, u"64bit"_s, u"32bit"_s, u"amd64"_s};
    return version.match(word).hasMatch() || arch.contains(word.toLower());
}
}

bool nameLooksLikeInstaller(const QString &fileName)
{
    const QString name = QFileInfo(fileName).fileName();
    static const QList<QRegularExpression> patterns = [] {
        QList<QRegularExpression> out;
        for (const char *glob : {"setup*", "install*", "*_setup*", "*installer*"})
            out.append(QRegularExpression(QRegularExpression::wildcardToRegularExpression(QString::fromLatin1(glob)),
                                          QRegularExpression::CaseInsensitiveOption));
        return out;
    }();
    return std::any_of(patterns.cbegin(), patterns.cend(), [&](const auto &p) { return p.match(name).hasMatch(); });
}

Kind kindOf(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return Kind::Other;
    const QByteArray head = file.read(kScanBytes);
    if (head.size() < 2 || !head.startsWith("MZ"))
        return Kind::Other;
    if (head.contains("Inno Setup Setup Data") || head.contains("InnoSetupLdrWindow"))
        return Kind::Inno;
    if (head.contains("\xEF\xBE\xAD\xDE" "NullsoftInst") || head.contains("Nullsoft Install System"))
        return Kind::Nsis;
    return Kind::Other;
}

bool looksLikeInstaller(const QString &path)
{
    return nameLooksLikeInstaller(path) || kindOf(path) != Kind::Other;
}

QString titleFromName(const QString &fileName)
{
    static const QRegularExpression tags(QStringLiteral(R"(\([^)]*\)|\[[^\]]*\])"));
    static const QSet<QString> small{u"a"_s,  u"an"_s, u"the"_s, u"of"_s, u"and"_s, u"in"_s,
                                     u"on"_s, u"to"_s, u"for"_s, u"at"_s, u"or"_s,  u"vs"_s};
    QString name = baseName(fileName);
    name.remove(tags);
    const bool dashed = !name.contains(u'_') && !name.contains(u' ');
    QStringList words = name.split(dashed ? QRegularExpression(QStringLiteral("[-]+")) : QRegularExpression(QStringLiteral("[_ ]+")),
                                   Qt::SkipEmptyParts);
    words.erase(std::remove_if(words.begin(), words.end(), isDropped), words.end());
    while (!words.isEmpty() && isNoise(words.first()))
        words.removeFirst();
    while (!words.isEmpty() && isNoise(words.last()))
        words.removeLast();
    for (int i = 0; i < words.size(); ++i) {
        QString &word = words[i];
        if (word != word.toLower())
            continue;
        if (i > 0 && small.contains(word))
            continue;
        word[0] = word[0].toUpper();
    }
    return words.join(u' ');
}

QString winePath(const QString &hostPath)
{
    QString path = QDir::cleanPath(hostPath);
    path.replace(u'/', u'\\');
    return QStringLiteral("Z:") + path;
}

Arguments arguments(Kind kind, const QString &folder, bool showWindows)
{
    Arguments out;
    out.folder = folder;
    if (kind == Kind::Other)
        return out;
    if (!showWindows) {
        if (kind == Kind::Inno)
            out.list = {u"/VERYSILENT"_s, u"/SUPPRESSMSGBOXES"_s, u"/NORESTART"_s, u"/SP-"_s};
        else
            out.list = {u"/S"_s};
    }
    if (folder.isEmpty())
        return out;
    if (kind == Kind::Inno) {
        out.list.append(QStringLiteral("/DIR=") + winePath(folder));
        return out;
    }
    static const QRegularExpression spaces(QStringLiteral(" {2,}"));
    out.folder = QDir::cleanPath(folder).replace(spaces, QStringLiteral(" "));
    const QStringList words = winePath(out.folder).split(u' ', Qt::SkipEmptyParts);
    out.list.append(QStringLiteral("/D=") + words.first());
    out.list.append(words.mid(1));
    return out;
}

Umu::Command build(const Run &run, QString *folder)
{
    const Arguments args = arguments(run.kind, run.folder, run.showWindows);
    if (folder)
        *folder = args.folder;
    Umu::Run umu;
    umu.umuRun = run.umuRun;
    umu.exe = run.installer;
    umu.prefixFolder = run.prefixFolder;
    umu.protonPath = run.protonPath;
    umu.gameId = run.gameId;
    umu.options.env = {{QStringLiteral("WINEDLLOVERRIDES"), QStringLiteral("winemenubuilder.exe=d")}};
    umu.options.args = args.list;
    return Umu::build(umu);
}
}

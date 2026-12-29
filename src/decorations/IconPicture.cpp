#include "IconPicture.h"

#include <QDBusConnection>
#include <QEvent>
#include <QGuiApplication>
#include <QIcon>
#include <QImageReader>
#include <QPainter>
#include <QPalette>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ArchDock
{

IconPictureSource iconPictureSource(const QString &icon)
{
    if (isThemeIcon(icon))
        return {{}, QIcon::fromTheme(icon).pixmap(QSize(iconPictureSide, iconPictureSide), 1.0).toImage()};
    const QUrl url(icon);
    if (url.isLocalFile()) return {url.toLocalFile(), {}};
    if (url.scheme() == QLatin1String("qrc")) return {QLatin1Char(':') + url.path(), {}};
    if (icon.startsWith(QLatin1Char('/')) || icon.startsWith(QLatin1Char(':'))) return {icon, {}};
    return {};
}

bool isThemeIcon(const QString &icon)
{
    return !icon.isEmpty() && !icon.startsWith(QLatin1Char('/')) && !icon.startsWith(QLatin1Char(':'))
        && QUrl(icon).scheme().isEmpty();
}

QString themeIconColours()
{
    const QPalette palette = QGuiApplication::palette();
    QString colours;
    for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::Window, QPalette::Highlight, QPalette::HighlightedText})
        colours += palette.color(QPalette::Active, role).name();
    return colours;
}

IconThemeWatch::IconThemeWatch()
{
    // Said once for every kind of icon (KIconLoader::emitChange), and every
    // program's own icons are read anew on the same notice: told a moment
    // after the last of them.
    m_settled.setSingleShot(true);
    m_settled.setInterval(250);
    connect(&m_settled, &QTimer::timeout, this, [this]() {
        ++m_revision;
        emit changed();
    });
    QDBusConnection::sessionBus().connect(QString(), QStringLiteral("/KIconLoader"), QStringLiteral("org.kde.KIconLoader"),
                                          QStringLiteral("iconChanged"), this, SLOT(themeChanged()));
    if (qGuiApp) qGuiApp->installEventFilter(this);
}

bool IconThemeWatch::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == qGuiApp && event->type() == QEvent::ApplicationPaletteChange) emit coloursChanged();
    return false;
}

IconThemeWatch &IconThemeWatch::instance()
{
    // Kept to the end, past the application's own.
    static auto *const watch = new IconThemeWatch;
    return *watch;
}

void IconThemeWatch::themeChanged()
{
    m_settled.start();
}

QImage iconPicture(const IconPictureSource &source)
{
    if (source.file.isEmpty()) return source.themed;
    QImageReader reader(source.file);
    // A drawing (an SVG) is drawn at the size it is wanted at.
    const QSize size = reader.size();
    if (size.isValid() && reader.format().startsWith("svg"))
        reader.setScaledSize(size.scaled(iconPictureSide, iconPictureSide, Qt::KeepAspectRatio));
    QImage picture = reader.read();
    // A file named ...@2x is no smaller for its name.
    picture.setDevicePixelRatio(1);
    return picture;
}

QImage pictureArea(const QImage &picture, const QRectF &area, int side)
{
    if (picture.isNull() || area.isEmpty() || side < 1) return {};
    const QSize wanted(side, side);
    if (area == QRectF(0, 0, 1, 1))
        return picture.size() == wanted ? picture : picture.scaled(wanted, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QImage part(wanted, QImage::Format_ARGB32_Premultiplied);
    part.fill(Qt::transparent);
    // The whole picture as large as makes the part that size.
    const double across = side / area.width(), down = side / area.height();
    QPainter painter(&part);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRectF(-area.x() * across, -area.y() * down, across, down), picture);
    return part;
}

QImage withoutEmptyRoom(const QImage &picture)
{
    if (picture.isNull()) return {};
    const QImage whole = picture.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    int left = whole.width(), right = -1, top = whole.height(), bottom = -1;
    for (int y = 0; y < whole.height(); ++y)
    {
        const QRgb *line = reinterpret_cast<const QRgb *>(whole.constScanLine(y));
        for (int x = 0; x < whole.width(); ++x)
        {
            // Fainter is a drawing's soft shadow, not the drawing.
            if (qAlpha(line[x]) < 32) continue;
            left = std::min(left, x);
            right = std::max(right, x);
            top = std::min(top, y);
            bottom = y;
        }
    }
    return right < left ? QImage() : whole.copy(QRect(QPoint(left, top), QPoint(right, bottom)));
}

bool isOnePiece(const QImage &picture)
{
    if (picture.isNull()) return false;
    const QImage small = picture.scaled(96, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_Alpha8);
    const int W = small.width(), H = small.height();
    std::vector<uint8_t> left(std::size_t(W) * H);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) left[std::size_t(y) * W + x] = small.constScanLine(y)[x] > 96;
    // Each piece filled from its first pixel on, and counted.
    int whole = 0, largest = 0;
    std::vector<int> open;
    for (int start = 0; start < W * H; ++start)
    {
        if (!left[std::size_t(start)]) continue;
        int size = 0;
        left[std::size_t(start)] = 0;
        open.push_back(start);
        while (!open.empty())
        {
            const int at = open.back(), x = at % W, y = at / W;
            open.pop_back();
            ++size;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                {
                    const int X = x + dx, Y = y + dy;
                    if (X < 0 || Y < 0 || X >= W || Y >= H || !left[std::size_t(Y) * W + X]) continue;
                    left[std::size_t(Y) * W + X] = 0;
                    open.push_back(Y * W + X);
                }
        }
        whole += size;
        largest = std::max(largest, size);
    }
    return whole > 0 && largest >= 0.92 * whole;
}

float lightnessOf(const QImage &picture)
{
    const QImage small = picture.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    double light = 0, whole = 0;
    for (int y = 0; y < small.height(); ++y)
    {
        const QRgb *line = reinterpret_cast<const QRgb *>(small.constScanLine(y));
        for (int x = 0; x < small.width(); ++x)
        {
            light += 0.299 * qRed(line[x]) + 0.587 * qGreen(line[x]) + 0.114 * qBlue(line[x]);
            whole += qAlpha(line[x]);
        }
    }
    return whole > 0 ? float(light / whole) : 0;
}

float fillOf(const QImage &picture)
{
    if (picture.isNull()) return 0;
    const QImage small = picture.scaled(48, 48, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_Alpha8);
    double whole = 0;
    for (int y = 0; y < small.height(); ++y)
        for (int x = 0; x < small.width(); ++x) whole += small.constScanLine(y)[x];
    return float(whole / 255 / (small.width() * small.height()));
}

bool isOneGrey(const QImage &picture)
{
    const QImage small = picture.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_ARGB32);
    double whole = 0, colour = 0, light = 0, squares = 0;
    for (int y = 0; y < small.height(); ++y)
    {
        const QRgb *line = reinterpret_cast<const QRgb *>(small.constScanLine(y));
        for (int x = 0; x < small.width(); ++x)
        {
            const double share = qAlpha(line[x]) / 255.0;
            const auto [least, most] = std::minmax({qRed(line[x]), qGreen(line[x]), qBlue(line[x])});
            const double grey = (least + most) / 510.0;
            whole += share;
            colour += share * (most - least) / 255;
            light += share * grey;
            squares += share * grey * grey;
        }
    }
    if (!(whole > 0)) return false;
    const double mean = light / whole;
    return colour < 0.1 * whole && squares / whole - mean * mean < 0.08 * 0.08;
}

QString hiltPieceOf(const QImage &picture)
{
    const float fill = fillOf(picture);
    const double sides = picture.isNull() ? 0 : double(picture.width()) / picture.height();
    if (fill > 0.98f && sides > 0.5 && sides < 2) return QStringLiteral("round");
    if (isOneGrey(picture)) return QStringLiteral("symbol");
    // Two sides about as long, or its piece of the hilt would be thin.
    if (fill > 0.6f && sides > 0.8 && sides < 1.25 && isOnePiece(picture)) return QStringLiteral("whole");
    return lightnessOf(picture) > 0.35f ? QStringLiteral("dark") : QStringLiteral("light");
}

QString launcherPieceOf(const QImage &picture, bool symbolic)
{
    if (isOnePiece(picture)) return symbolic ? QStringLiteral("shape") : QStringLiteral("whole");
    if (symbolic) return QStringLiteral("symbol");
    return lightnessOf(picture) > 0.6f ? QStringLiteral("dark") : QStringLiteral("light");
}

bool isDisc(const QImage &picture)
{
    if (picture.isNull()) return false;
    const double sides = double(picture.width()) / picture.height();
    if (sides < 0.93 || sides > 1.07) return false;
    // Seen all the way round just inside its rim, and not in its box's corners.
    const QImage small = picture.scaled(64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_Alpha8);
    int rim = 0;
    for (int k = 0; k < 64; ++k)
    {
        const double a = 2 * M_PI * k / 64;
        const int x = std::clamp(int(32 + 28 * std::cos(a)), 0, 63), y = std::clamp(int(32 + 28 * std::sin(a)), 0, 63);
        rim += small.constScanLine(y)[x] > 127;
    }
    int corners = 0;
    for (const int x : {2, 61})
        for (const int y : {2, 61}) corners += small.constScanLine(y)[x] > 127;
    return rim >= 60 && corners == 0;
}

} // namespace ArchDock

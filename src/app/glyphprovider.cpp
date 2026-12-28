// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "glyphprovider.h"

#include <QPainter>
#include <QPainterPath>
#include <QUrl>

QImage GlyphProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QStringView name = QStringView(id).left(id.indexOf(u'/'));
    const QColor color(u'#' + id.section(u'/', 1, 1).left(6));
    const int side = requestedSize.width() > 0 ? requestedSize.width() : 24;
    QImage image(side, side, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    if (size)
        *size = image.size();

    QPainterPath path, dots;
    const auto line = [&path](std::initializer_list<QPointF> points) {
        path.moveTo(*points.begin());
        for (const QPointF *p = points.begin() + 1; p != points.end(); ++p)
            path.lineTo(*p);
    };
    const auto arc = [&path](double cx, double cy, double r, double from, double span) {
        const QRectF box(cx - r, cy - r, 2 * r, 2 * r);
        path.arcMoveTo(box, from);
        path.arcTo(box, from, span);
    };
    const auto circle = [&path](double cx, double cy, double r) { path.addEllipse(QPointF(cx, cy), r, r); };
    const auto dot = [&dots](double cx, double cy, double r) { dots.addEllipse(QPointF(cx, cy), r, r); };

    if (name == u"system") {
        path.addRoundedRect(QRectF(3.5, 4.5, 17, 11.5), 2, 2);
        line({{8.5, 19.8}, {15.5, 19.8}});
        line({{12, 16}, {12, 19.8}});
    } else if (name == u"appearance") {
        circle(12, 12, 8.5);
        dots.moveTo(12, 3.5);
        dots.arcTo(QRectF(3.5, 3.5, 17, 17), 90, -180);
        dots.closeSubpath();
    } else if (name == u"network") {
        arc(12, 18, 12, 45, 90);
        arc(12, 18, 7.6, 45, 90);
        dot(12, 17.4, 1.6);
    } else if (name == u"bluetooth") {
        line({{7, 8}, {17, 16}, {12, 20.5}, {12, 3.5}, {17, 8}, {7, 16}});
    } else if (name == u"sound") {
        line({{4, 9.5}, {7.5, 9.5}, {12, 5.5}, {12, 18.5}, {7.5, 14.5}, {4, 14.5}, {4, 9.5}});
        arc(12, 12, 4, -45, 90);
        arc(12, 12, 7.8, -45, 90);
    } else if (name == u"display") {
        path.addRoundedRect(QRectF(2.8, 6, 12, 9), 1.8, 1.8);
        line({{6.5, 18.5}, {11, 18.5}});
        path.addRoundedRect(QRectF(17.6, 8.5, 4, 10), 1.2, 1.2);
    } else if (name == u"input") {
        path.addRoundedRect(QRectF(2.8, 6.5, 18.4, 11), 2.2, 2.2);
        for (double x : {6.4, 10.1, 13.8, 17.5})
            dot(x, 10.3, 0.95);
        line({{8, 14}, {16, 14}});
    } else if (name == u"power") {
        path.addRoundedRect(QRectF(3, 7.5, 15.5, 9), 2.2, 2.2);
        line({{21, 10.6}, {21, 13.4}});
        dots.addRoundedRect(QRectF(5.4, 9.9, 7, 4.2), 0.9, 0.9);
    } else if (name == u"apps") {
        for (double x : {4.0, 13.5})
            for (double y : {4.0, 13.5})
                path.addRoundedRect(QRectF(x, y, 6.5, 6.5), 1.8, 1.8);
    } else if (name == u"privacy") {
        path.addRoundedRect(QRectF(5, 10.5, 14, 9.5), 2.2, 2.2);
        path.moveTo(8, 10.5);
        path.lineTo(8, 8);
        path.arcTo(QRectF(8, 4, 8, 8), 180, -180);
        path.lineTo(16, 10.5);
        dot(12, 15.2, 1.4);
    } else if (name == u"users") {
        circle(12, 8.2, 3.8);
        arc(12, 21, 7.6, 12, 156);
    } else if (name == u"region") {
        circle(12, 12, 8.5);
        line({{3.6, 12}, {20.4, 12}});
        path.addEllipse(QPointF(12, 12), 3.8, 8.5);
    } else if (name == u"updates") {
        arc(12, 12, 7.8, 25, 130);
        arc(12, 12, 7.8, 205, 130);
        line({{19.6, 5}, {19.2, 9}, {15.2, 8.4}});
        line({{4.4, 19}, {4.8, 15}, {8.8, 15.6}});
    } else if (name == u"about") {
        circle(12, 12, 8.5);
        line({{12, 11.3}, {12, 16.2}});
        dot(12, 8, 1.15);
    } else if (name == u"more") {
        for (double x : {5.0, 12.0, 19.0})
            dot(x, 12, 1.8);
    } else if (name == u"back") {
        line({{14.5, 5.5}, {8, 12}, {14.5, 18.5}});
    } else if (name == u"next") {
        line({{9.5, 7}, {14.5, 12}, {9.5, 17}});
    } else if (name == u"open") {
        line({{7, 9.5}, {12, 14.5}, {17, 9.5}});
    } else if (name == u"close") {
        line({{6.5, 6.5}, {17.5, 17.5}});
        line({{17.5, 6.5}, {6.5, 17.5}});
    } else if (name == u"check") {
        line({{5, 12.5}, {9.5, 17}, {19, 7.5}});
    } else if (name == u"lock") {
        path.addRoundedRect(QRectF(6.5, 11, 11, 8), 1.8, 1.8);
        arc(12, 11, 3.2, 0, 180);
    } else if (name == u"cable") {
        path.addRoundedRect(QRectF(5, 5, 14, 11), 2, 2);
        line({{12, 16}, {12, 20}});
        for (double x : {9.0, 12.0, 15.0})
            line({{x, 8.2}, {x, 10.4}});
    } else if (name == u"leaf") {
        path.moveTo(19.5, 4.5);
        path.cubicTo(8.5, 4.5, 4.5, 9, 6.8, 17.2);
        path.cubicTo(15, 19.5, 19.5, 15.5, 19.5, 4.5);
        line({{4.5, 19.5}, {13, 11}});
    } else if (name == u"gauge") {
        arc(12, 14, 8.2, -25, 230);
        line({{12, 14}, {12, 9.2}});
        dot(12, 14, 1.5);
    } else if (name == u"bolt") {
        line({{13.2, 3.5}, {5.5, 13.6}, {11.4, 13.6}, {10.6, 20.5}, {18.5, 10.2}, {12.6, 10.2}, {13.2, 3.5}});
    } else if (name == u"mic") {
        path.addRoundedRect(QRectF(9, 3.5, 6, 11), 3, 3);
        arc(12, 11.5, 6, 180, 180);
        line({{12, 17.5}, {12, 20.5}});
    } else if (name == u"muted") {
        line({{4, 9.5}, {7.5, 9.5}, {12, 5.5}, {12, 18.5}, {7.5, 14.5}, {4, 14.5}, {4, 9.5}});
        line({{15.5, 9.5}, {20.5, 14.5}});
        line({{20.5, 9.5}, {15.5, 14.5}});
    }

    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(side / 24.0, side / 24.0);
    p.strokePath(path, QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.fillPath(dots, color);
    return image;
}

QImage AvatarProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QImage photo(QUrl(QUrl::fromPercentEncoding(id.toUtf8())).toLocalFile());
    if (photo.isNull())
        return {};
    const int side = requestedSize.width() > 0 ? requestedSize.width() : 96;
    QImage out(side, side, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QBrush(photo.scaled(side, side, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)));
    p.drawEllipse(0, 0, side, side);
    if (size)
        *size = out.size();
    return out;
}

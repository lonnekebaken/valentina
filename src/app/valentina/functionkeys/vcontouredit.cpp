/************************************************************************
 **
 **  @file   vcontouredit.cpp
 **  @date   January 2, 2027
 **
 **  @brief  Builds derived pieces
 **  @copyright
 **  This source code is part of the Valentina project, a pattern making
 **  program, whose allow create and modeling patterns of clothing.
 **  Copyright (C) 2027 Valentina project
 **  <https://gitlab.com/smart-pattern/valentina> All Rights Reserved.
 **
 **  Valentina is free software: you can redistribute it and/or modify
 **  it under the terms of the GNU General Public License as published by
 **  the Free Software Foundation, either version 3 of the License, or
 **  (at your option) any later version.
 **
 **  Valentina is distributed in the hope that it will be useful,
 **  but WITHOUT ANY WARRANTY; without even the implied warranty of
 **  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 **  GNU General Public License for more details.
 **
 **  You should have received a copy of the GNU General Public License
 **  along with Valentina.  If not, see <http://www.gnu.org/licenses/>.
 **
 *************************************************************************/
#include "vcontouredit.h"

#include <QCoreApplication>
#include <QLineF>
#include <QPolygonF>
#include <QSet>
#include <QUuid>
#include <QtMath>

#include "../ifc/ifcdef.h"
#include "../vgeometry/vabstractcurve.h"
#include "../vgeometry/vpointf.h"
#include "../vmisc/exception/vexception.h"
#include "../vmisc/vabstractvalapplication.h"
#include "../vpatterndb/vcontainer.h"
#include "../vpatterndb/vpiece.h"
#include "../xml/vpattern.h"
#include "vpatternedit.h"

namespace
{
const QString tagDetail = QStringLiteral("detail");    // NOLINT
const QString attrBefore = QStringLiteral("before");   // NOLINT
const QString attrAfter = QStringLiteral("after");     // NOLINT
const QString attrReverse = QStringLiteral("reverse"); // NOLINT

//---------------------------------------------------------------------------------------------------------------------
auto Translate(const char *text) -> QString
{
    return QCoreApplication::translate("VContourEdit", text);
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Nearest crossing of a curve with a line in both directions. */
auto CurveCrossing(const QVector<QPointF> &points, const QPointF &origin, qreal angle, QPointF *crossing) -> bool
{
    bool found = false;
    for (const qreal direction : {angle, angle + 180})
    {
        QPointF point;
        if (VAbstractCurve::CurveIntersectAxis(origin, direction, points, &point)
            && (!found || QLineF(origin, point).length() < QLineF(origin, *crossing).length()))
        {
            *crossing = point;
            found = true;
        }
    }
    return found;
}
} // namespace

//---------------------------------------------------------------------------------------------------------------------
auto VContourItem::With(quint32 newObject) const -> VContourItem
{
    VContourItem item = *this;
    item.object = newObject;
    return item;
}

//---------------------------------------------------------------------------------------------------------------------
VContourEdit::VContourEdit(VPatternEdit &edit, VPattern *doc, const VContainer *data, quint32 piece)
  : m_edit(edit),
    m_doc(doc),
    m_data(data),
    m_detail(FindDetail(piece))
{
    if (m_detail.isNull())
    {
        throw VException(Translate("Dit patroondeel staat niet in het actieve patroonblok."));
    }

    m_items = ReadItems(m_detail.firstChildElement(VAbstractPattern::TagNodes));

    QDomElement record = m_detail.firstChildElement(QStringLiteral("iPaths")).firstChildElement();
    while (!record.isNull())
    {
        const QDomElement path = FindModel(record.attribute(VAbstractPattern::AttrPath).toUInt());
        if (!path.isNull())
        {
            VContourPath item;
            item.name = path.attribute(AttrName);
            item.penStyle = path.attribute(AttrTypeLine, item.penStyle);
            item.cut = path.attribute(QStringLiteral("cut")) == trueStr;
            item.items = ReadItems(path.firstChildElement(VAbstractPattern::TagNodes));
            m_paths.append(item);
        }
        record = record.nextSiblingElement();
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::FindDetail(quint32 id) const -> QDomElement
{
    QDomElement element = m_edit.Block(VAbstractPattern::TagDetails).firstChildElement(tagDetail);
    while (!element.isNull() && element.attribute(VDomDocument::AttrId).toUInt() != id)
    {
        element = element.nextSiblingElement(tagDetail);
    }
    return element;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::FindModel(quint32 id) const -> QDomElement
{
    QDomElement element = m_edit.Block(VAbstractPattern::TagModeling).firstChildElement();
    while (!element.isNull() && element.attribute(VDomDocument::AttrId).toUInt() != id)
    {
        element = element.nextSiblingElement();
    }
    return element;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::ReadItems(const QDomElement &nodes) const -> VContourItems
{
    VContourItems items;
    QDomElement node = nodes.firstChildElement(VAbstractPattern::TagNode);
    while (!node.isNull())
    {
        VContourItem item;
        item.model = node.attribute(AttrIdObject).toUInt();
        const QDomElement model = FindModel(item.model);
        if (!model.isNull() && node.attribute(VAbstractPattern::AttrNodeExcluded, falseStr) != trueStr
            && node.attribute(VAbstractPattern::AttrNodeExcluded) != QLatin1String("1"))
        {
            item.object = model.attribute(AttrIdObject).toUInt();
            item.curve = node.attribute(AttrType) != QLatin1String("NodePoint");
            const QString reverse = node.attribute(attrReverse, falseStr);
            item.reverse = reverse == trueStr || reverse == QLatin1String("1");
            item.node = node.cloneNode(true).toElement();
            items.append(item);
        }
        node = node.nextSiblingElement(VAbstractPattern::TagNode);
    }
    return items;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::IndexOf(quint32 node) const -> int
{
    for (int i = 0; i < m_items.size(); ++i)
    {
        if (m_items.at(i).model == node)
        {
            return i;
        }
    }
    throw VException(Translate("Dit punt ligt niet op de contour van het patroondeel."));
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Position(quint32 object) const -> QPointF
{
    return static_cast<QPointF>(*m_data->GeometricObject<VPointF>(object));
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Name(quint32 object) const -> QString
{
    return m_data->GetGObject(object)->name();
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Range(int first, int last) const -> VContourItems
{
    VContourItems items;
    const int count = static_cast<int>(m_items.size());
    for (int i = first;; i = (i + 1) % count)
    {
        items.append(m_items.at(i));
        if (i == last)
        {
            return items;
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Inserted(int index, bool forward, const VContourItems &points) const -> VContourItems
{
    const int count = static_cast<int>(m_items.size());
    const int neighbour = (index + (forward ? 1 : count - 1)) % count;
    VContourItems items;
    for (int i = 0; i < count; ++i)
    {
        const VContourItem &item = m_items.at(i);
        if (i == neighbour && item.curve)
        {
            VContourItem copy = item;
            items.append(item);
            items.append(points);
            items.append(copy);
            continue;
        }
        if (i == index && !forward && !m_items.at(neighbour).curve)
        {
            items.append(points);
        }
        items.append(item);
        if (i == index && forward && !m_items.at(neighbour).curve)
        {
            items.append(points);
        }
    }
    return items;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Objects(const VContourItems &items, const QVector<VContourPath> &paths) -> QVector<quint32>
{
    QVector<quint32> objects;
    const auto Add = [&objects](const VContourItems &list)
    {
        for (const VContourItem &item : list)
        {
            if (!objects.contains(item.object))
            {
                objects.append(item.object);
            }
        }
    };
    Add(items);
    for (const VContourPath &path : paths)
    {
        Add(path.items);
    }
    return objects;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Mapped(const VContourItems &items, const QHash<quint32, quint32> &ids) -> VContourItems
{
    VContourItems result;
    result.reserve(items.size());
    for (const VContourItem &item : items)
    {
        result.append(item.With(ids.value(item.object, item.object)));
    }
    return result;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Mapped(const QVector<VContourPath> &paths, const QHash<quint32, quint32> &ids)
    -> QVector<VContourPath>
{
    QVector<VContourPath> result = paths;
    for (VContourPath &path : result)
    {
        path.items = Mapped(path.items, ids);
    }
    return result;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Reversed(const VContourItems &items) -> VContourItems
{
    VContourItems result;
    result.reserve(items.size());
    for (auto i = items.crbegin(); i != items.crend(); ++i)
    {
        VContourItem item = *i;
        item.reverse = !item.reverse;
        std::swap(item.before, item.after);
        if (!item.node.isNull())
        {
            item.node = item.node.cloneNode(true).toElement();
            const QString before = item.node.attribute(attrBefore);
            const QString after = item.node.attribute(attrAfter);
            const auto Set = [&item](const QString &name, const QString &value)
            { value.isEmpty() ? item.node.removeAttribute(name) : item.node.setAttribute(name, value); };
            Set(attrBefore, after);
            Set(attrAfter, before);

            // The edges before and after the point have changed places.
            QString angle = item.node.attribute(VAbstractPattern::AttrNodePassmarkAngle);
            const QString left = QStringLiteral("Left");
            const QString right = QStringLiteral("Right");
            if (angle.endsWith(left))
            {
                item.node.setAttribute(VAbstractPattern::AttrNodePassmarkAngle, angle.replace(left, right));
            }
            else if (angle.endsWith(right))
            {
                item.node.setAttribute(VAbstractPattern::AttrNodePassmarkAngle, angle.replace(right, left));
            }
        }
        result.append(item);
    }
    return result;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::NewPoint(quint32 object, bool notch) -> VContourItem
{
    VContourItem item;
    item.object = object;
    item.notch = notch;
    item.fresh = true;
    return item;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Seam(const VContourItem &item, bool before) -> QString
{
    if (const QString value = before ? item.before : item.after; !value.isEmpty())
    {
        return value;
    }
    return item.fresh ? QString() : item.node.attribute(before ? attrBefore : attrAfter, currentSeamAllowance);
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::CrossSeam(int index, qreal angle) const -> QString
{
    const int count = static_cast<int>(m_items.size());
    const auto Slope = [this, index, angle, count](int step) -> qreal
    {
        for (int i = 1; i < count; ++i)
        {
            const VContourItem &item = m_items.at((index + i * step) % count);
            if (item.curve)
            {
                continue;
            }
            if (const QLineF line(Position(m_items.at(index).object), Position(item.object)); line.length() > 1)
            {
                return qAbs(qSin(qDegreesToRadians(line.angle() - angle)));
            }
        }
        return 0;
    };
    return Seam(m_items.at(index), Slope(count - 1) > Slope(1));
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief New points get the seam allowance of the edge that they lie on. */
void VContourEdit::FillSeams(VContourItems &items) const
{
    const int count = static_cast<int>(items.size());
    const auto Known = [&items, count](int index, int step) -> QString
    {
        for (int i = 1; i < count; ++i)
        {
            const VContourItem &item = items.at((index + i * step + i * count) % count);
            if (!item.curve && !Seam(item, step > 0).isEmpty())
            {
                return Seam(item, step > 0);
            }
        }
        return currentSeamAllowance;
    };

    VContourItems result = items;
    for (int i = 0; i < count; ++i)
    {
        VContourItem &item = result[i];
        if (item.curve || !item.fresh)
        {
            continue;
        }
        const QString start = Known(i, -1);
        const QString end = Known(i, 1);
        QString seam = start;
        if (const qreal place = m_places.value(item.object, 0); start != end && place > 0)
        {
            seam = QStringLiteral("(%1) + ((%2) - (%1))*%3").arg(start, end).arg(place, 0, 'f', 5);
        }
        item.before = item.before.isEmpty() ? seam : item.before;
        item.after = item.after.isEmpty() ? seam : item.after;
    }
    items = result;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Polygon(const VContourItems &items) const -> QVector<QPointF>
{
    QVector<QPointF> polygon;
    for (int i = 0; i < items.size(); ++i)
    {
        const VContourItem &item = items.at(i);
        if (!item.curve)
        {
            polygon.append(Position(item.object));
            continue;
        }

        QVector<QPointF> points = m_data->GeometricObject<VAbstractCurve>(item.object)->GetPoints();
        if (item.reverse)
        {
            std::reverse(points.begin(), points.end());
        }

        // A point next to the curve can lie halfway. Take only the part between the neighbours.
        const auto Nearest = [&points](const QPointF &position, vsizetype fallback) -> vsizetype
        {
            vsizetype best = fallback;
            qreal distance = INT_MAX;
            for (vsizetype k = 0; k < points.size(); ++k)
            {
                if (const qreal length = QLineF(points.at(k), position).length(); length < distance)
                {
                    distance = length;
                    best = k;
                }
            }
            return distance > ToPixel(0.5, Unit::Cm) ? fallback : best;
        };
        const vsizetype first = i > 0 && !items.at(i - 1).curve ? Nearest(Position(items.at(i - 1).object), 0) : 0;
        const vsizetype last = i + 1 < items.size() && !items.at(i + 1).curve
                                   ? Nearest(Position(items.at(i + 1).object), points.size() - 1)
                                   : points.size() - 1;
        for (vsizetype k = first; k <= last; ++k)
        {
            polygon.append(points.at(k));
        }
    }
    return polygon;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::Center(const QVector<QPointF> &polygon) -> QPointF
{
    if (polygon.isEmpty())
    {
        return {};
    }
    // Centre of gravity. It lies on the right side of a line along the piece, also for a narrow strip.
    const QPointF origin = polygon.constFirst();
    QPointF sum;
    qreal area = 0;
    for (int i = 0; i < polygon.size(); ++i)
    {
        const QPointF p1 = polygon.at(i) - origin;
        const QPointF p2 = polygon.at((i + 1) % polygon.size()) - origin;
        const qreal part = p1.x() * p2.y() - p2.x() * p1.y();
        area += part;
        sum += (p1 + p2) * part;
    }
    return qFuzzyIsNull(area) ? QPolygonF(polygon).boundingRect().center() : origin + sum / (3 * area);
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::PathsInside(const QVector<QPointF> &polygon) const -> QVector<VContourPath>
{
    QVector<VContourPath> paths;
    for (const VContourPath &path : m_paths)
    {
        QPointF center;
        const QVector<QPointF> points = Polygon(path.items);
        for (const QPointF &point : points)
        {
            center += point / static_cast<qreal>(points.size());
        }
        if (QPolygonF(polygon).containsPoint(center, Qt::OddEvenFill))
        {
            paths.append(path);
        }
    }
    return paths;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::EdgePoint(int index, bool forward, const QString &distance, qreal value) const -> quint32
{
    const int count = static_cast<int>(m_items.size());
    const VContourItem &origin = m_items.at(index);
    const VContourItem &next = m_items.at((index + (forward ? 1 : count - 1)) % count);
    const qreal pixels = VAbstractValApplication::VApp()->toPixel(value);

    if (!next.curve)
    {
        const qreal edge = QLineF(Position(origin.object), Position(next.object)).length();
        if (edge < pixels)
        {
            throw VException(Translate("De afstand is groter dan de lengte van de contourlijn."));
        }
        const quint32 point = m_edit.AlongLine(origin.object, next.object, distance);
        m_places.insert(point, forward ? pixels / edge : 1 - pixels / edge);
        return point;
    }

    const auto curve = m_data->GeometricObject<VAbstractCurve>(next.object);
    const QPointF position = Position(origin.object);
    const qreal length = curve->GetLength();
    const QVector<QPointF> points = curve->GetPoints();
    qreal start = QLineF(points.constFirst(), position).length() < 1 ? 0 : length;
    if (start > 0 && QLineF(points.constLast(), position).length() >= 1)
    {
        start = curve->GetLengthByPoint(position);
        if (start < 0)
        {
            throw VException(Translate("Het punt ligt niet op de curve ernaast."));
        }
    }

    // Away from the point: along the curve, or back when the contour walks over it in the other direction.
    const bool along = forward != next.reverse;
    const qreal result = along ? start + pixels : start - pixels;
    if (result < 0 || result > length)
    {
        throw VException(Translate("De afstand is groter dan de lengte van de contourlijn."));
    }

    const QString sign = along ? QStringLiteral("+") : QStringLiteral("-");
    QString from;
    if (start >= length)
    {
        from = curve->name();
    }
    else if (start > 0)
    {
        from = QString::number(VAbstractValApplication::VApp()->fromPixel(start), 'f', 4);
    }
    const quint32 point = m_edit.CutCurve(next.object,
                                          from.isEmpty() ? distance
                                                         : QStringLiteral("%1 %2 (%3)").arg(from, sign, distance));
    m_places.insert(point, forward ? pixels / length : 1 - pixels / length);
    return point;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::FoldedPoint(int index,
                               bool forward,
                               const QString &axis,
                               qreal axisAngle,
                               const QString &distance,
                               qreal value,
                               int side,
                               const QString &shift,
                               bool back) const -> quint32
{
    const int count = static_cast<int>(m_items.size());
    const VContourItem &origin = m_items.at(index);
    const qreal pixels = VAbstractValApplication::VApp()->toPixel(value);

    // A dart of width zero leaves an edge without a direction. Skip those.
    const auto Short = [this, &origin, pixels](const VContourItem &item) -> bool
    {
        const qreal length = item.curve ? m_data->GeometricObject<VAbstractCurve>(item.object)->GetLength()
                                        : QLineF(Position(origin.object), Position(item.object)).length();
        return length < pixels * 0.05;
    };
    const int step = forward ? 1 : count - 1;
    int neighbour = (index + step) % count;
    while (neighbour != index && Short(m_items.at(neighbour)))
    {
        neighbour = (neighbour + step) % count;
    }
    const VContourItem &next = m_items.at(neighbour);

    const QString away = QStringLiteral("%1 %2 90").arg(axis, side > 0 ? QStringLiteral("+") : QStringLiteral("-"));
    const QString way = back
                            ? QStringLiteral("%1 %2 90").arg(axis, side > 0 ? QStringLiteral("-") : QStringLiteral("+"))
                            : away;
    const auto Shifted = [this, &shift, &way](quint32 point) -> quint32
    { return shift.isEmpty() ? point : m_edit.EndLine(point, shift, way); };

    const QPointF position = Position(origin.object);
    QLineF helper(position, position + QPointF(pixels, 0));
    helper.setAngle(axisAngle + 90 * side);
    helper.setLength(pixels);

    bool usable = false;
    if (next.curve)
    {
        QPointF crossing;
        const QVector<QPointF> points = m_data->GeometricObject<VAbstractCurve>(next.object)->GetPoints();
        usable = CurveCrossing(points, helper.p2(), axisAngle, &crossing)
                 && QLineF(helper.p2(), crossing).length() < 3 * pixels;
        if (usable)
        {
            const quint32 parallel = m_edit.EndLine(origin.object, distance, away);
            const QLineF line(helper.p2(), crossing);
            const bool opposite = line.length() > 0.01 && qCos(qDegreesToRadians(line.angle() - axisAngle)) < 0;
            const quint32 point = m_edit.CurveIntersectAxis(next.object,
                                                            parallel,
                                                            opposite ? QStringLiteral("%1 + 180").arg(axis) : axis);
            return Shifted(point);
        }
    }
    else
    {
        const QLineF edge(position, Position(next.object));
        const qreal angle = qAbs(edge.angle() - axisAngle);
        const qreal slope = qAbs(qSin(qDegreesToRadians(angle)));
        usable = slope > 0.3; // almost parallel to the fold line: the crossing runs away
        if (usable)
        {
            const quint32 parallel = m_edit.EndLine(origin.object, distance, away);
            const quint32 point = m_edit.LineIntersectAxis(parallel, origin.object, next.object, axis);
            return Shifted(point);
        }
    }

    // No usable edge. Use a straight seam end.
    return Shifted(m_edit.EndLine(origin.object, distance, away));
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::WriteModel(const VContourItem &item) const -> quint32
{
    QDomElement model;
    if (!item.modelType.isEmpty())
    {
        model = m_doc->createElement(VAbstractPattern::TagSpline);
        model.setAttribute(AttrType, item.modelType);
    }
    else if (item.model != NULL_ID)
    {
        model = FindModel(item.model).cloneNode(true).toElement();
    }
    else if (!item.curve)
    {
        model = m_doc->createElement(VAbstractPattern::TagPoint);
        model.setAttribute(AttrType, QStringLiteral("modeling"));
        model.setAttribute(AttrMx, QStringLiteral("0.1"));
        model.setAttribute(AttrMy, QStringLiteral("0.1"));
        model.setAttribute(AttrShowLabel, trueStr);
    }
    else
    {
        throw VException(Translate("Onbekende curve in de contour."));
    }

    const quint32 id = m_edit.NextId();
    model.setAttribute(VDomDocument::AttrId, id);
    model.setAttribute(AttrIdObject, item.object);
    m_edit.Block(VAbstractPattern::TagModeling).appendChild(model);
    return id;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::WriteNodes(const VContourItems &items, bool reuse) const -> QDomElement
{
    QDomElement nodes = m_doc->createElement(VAbstractPattern::TagNodes);
    QSet<quint32> used;
    for (const VContourItem &item : items)
    {
        QDomElement node;
        if (!item.node.isNull())
        {
            node = item.node.cloneNode(true).toElement();
        }
        else
        {
            node = m_doc->createElement(VAbstractPattern::TagNode);
            node.setAttribute(AttrType, QStringLiteral("NodePoint"));
        }

        if (item.curve)
        {
            node.setAttribute(attrReverse, item.reverse ? QStringLiteral("1") : QStringLiteral("0"));
        }
        if (!item.before.isEmpty())
        {
            node.setAttribute(attrBefore, item.before);
        }
        if (!item.after.isEmpty())
        {
            node.setAttribute(attrAfter, item.after);
        }
        if (item.notch)
        {
            node.setAttribute(VAbstractPattern::AttrNodePassmark, trueStr);
            node.setAttribute(VAbstractPattern::AttrNodePassmarkLine, QStringLiteral("one"));
            node.setAttribute(VAbstractPattern::AttrNodePassmarkAngle, QStringLiteral("straightforward"));
        }
        if (!item.modelType.isEmpty())
        {
            node.setAttribute(AttrType,
                              item.modelType == QLatin1String("modelingPath") ? QStringLiteral("NodeSplinePath")
                                                                              : QStringLiteral("NodeSpline"));
        }

        quint32 model = item.model;
        if (!reuse || model == NULL_ID || used.contains(model))
        {
            model = WriteModel(item);
        }
        used.insert(model);
        node.setAttribute(AttrIdObject, model);
        nodes.appendChild(node);
    }
    return nodes;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::WritePath(const VContourPath &path) const -> quint32
{
    QDomElement element = m_doc->createElement(VAbstractPattern::TagPath);
    const QDomElement nodes = WriteNodes(path.items, false);
    const quint32 id = m_edit.NextId();
    element.setAttribute(VDomDocument::AttrId, id);
    element.setAttribute(AttrName, path.name);
    element.setAttribute(AttrType, QStringLiteral("2"));
    element.setAttribute(AttrTypeLine, path.penStyle);
    element.setAttribute(QStringLiteral("cut"), path.cut ? trueStr : falseStr);
    element.appendChild(nodes);
    m_edit.Block(VAbstractPattern::TagModeling).appendChild(element);
    return id;
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::IsParsed(quint32 object) const -> bool
{
    return m_data->CalculationGObjects()->count(object) != 0;
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Same contour from an outer corner. The seam allowance goes wrong when a contour starts in an opening. */
auto VContourEdit::Started(const VContourItems &items) const -> VContourItems
{
    const QPointF center = Center(Polygon(m_items));
    int start = 0;
    qreal distance = -1;
    for (int i = 0; i < items.size(); ++i)
    {
        const VContourItem &item = items.at(i);
        // A point with a notch can lie at the opening.
        if (item.curve || item.fresh || item.notch || !IsParsed(item.object))
        {
            continue;
        }
        if (const qreal length = QLineF(center, Position(item.object)).length(); length > distance)
        {
            distance = length;
            start = i;
        }
    }
    return items.mid(start) + items.mid(0, start);
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief The pins stay behind in the old piece. Puts the labels and the grain line in the middle of the new one. */
void VContourEdit::PlaceLabels(QDomElement &detail, const QRectF &area) const
{
    const VAbstractValApplication *app = VAbstractValApplication::VApp();
    const QString attrWidth = QStringLiteral("width");
    const QString attrHeight = QStringLiteral("height");
    const QString attrLength = QStringLiteral("length");
    for (const QString &tag :
         {VAbstractPattern::TagData, VAbstractPattern::TagPatternInfo, VAbstractPattern::TagGrainline})
    {
        QDomElement child = detail.firstChildElement(tag);
        if (child.isNull())
        {
            continue;
        }
        for (const QString &pin : {QStringLiteral("centerPin"),
                                   QStringLiteral("topPin"),
                                   QStringLiteral("bottomPin"),
                                   QStringLiteral("topLeftPin"),
                                   QStringLiteral("bottomRightPin")})
        {
            child.removeAttribute(pin);
        }

        QPointF position = area.center();
        if (tag == VAbstractPattern::TagGrainline)
        {
            const qreal length = area.height() * 0.6;
            child.setAttribute(attrLength, QString::number(app->fromPixel(length), 'f', 2));
            bool isNumber = false;
            const qreal angle = child.attribute(QStringLiteral("rotation")).toDouble(&isNumber);
            position = QPointF(area.left() + area.width() * 0.2, area.center().y())
                       - QLineF::fromPolar(length / 2, isNumber ? angle : 90).p2();
        }
        else
        {
            const QSizeF size(area.width() * 0.45, area.height() * 0.25);
            child.setAttribute(attrWidth, QString::number(app->fromPixel(size.width()), 'f', 2));
            child.setAttribute(attrHeight, QString::number(app->fromPixel(size.height()), 'f', 2));
            position -= QPointF(size.width() * 0.3, size.height() * (tag == VAbstractPattern::TagData ? 1 : -0.1));
        }
        child.setAttribute(AttrMx, QString::number(position.x(), 'f', 3));
        child.setAttribute(AttrMy, QString::number(position.y(), 'f', 3));
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto VContourEdit::CreatePiece(const QString &name, const VContourItems &items, const QVector<VContourPath> &paths)
    -> quint32
{
    QDomElement detail = m_detail.cloneNode(true).toElement();
    for (const QString &tag : {QStringLiteral("nodes"),
                               QStringLiteral("csa"),
                               QStringLiteral("iPaths"),
                               QStringLiteral("pins"),
                               QStringLiteral("placeLabels"),
                               VAbstractPattern::TagMirrorLine,
                               VAbstractPattern::TagOffsetLines})
    {
        if (const QDomElement child = detail.firstChildElement(tag); !child.isNull())
        {
            detail.removeChild(child);
        }
    }

    // A cut piece has its own middle. The place of points that are not parsed yet is not known.
    const bool known = std::all_of(items.cbegin(),
                                   items.cend(),
                                   [this](const VContourItem &item) { return IsParsed(item.object); });
    const QRectF area = QPolygonF(Polygon(known ? items : m_items)).boundingRect();
    PlaceLabels(detail, area);

    if (qFuzzyIsNull(m_right))
    {
        const QHash<quint32, VPiece> *pieces = m_data->DataPieces();
        for (const VPiece &piece : *pieces)
        {
            m_right = qMax(m_right, piece.MainPathPath(m_data).boundingRect().right() + piece.GetMx());
        }
    }

    const quint32 id = m_edit.NextId();
    detail.setAttribute(VDomDocument::AttrId, id);
    detail.setAttribute(AttrName, name);
    detail.setAttribute(QStringLiteral("uuid"), QUuid::createUuid().toString());
    detail.setAttribute(QStringLiteral("inLayout"), trueStr);
    const VAbstractValApplication *app = VAbstractValApplication::VApp();
    const qreal gap = ToPixel(8, Unit::Cm);
    detail.setAttribute(AttrMx, QString::number(app->fromPixel(m_right + gap - area.left()), 'f', 3));
    m_right += gap + area.width() * 1.3;

    VContourItems filled = Started(items);
    FillSeams(filled);
    const QDomElement nodes = WriteNodes(filled, false);
    QDomElement before = detail.firstChildElement(VAbstractPattern::TagGrainline);
    before.isNull() ? detail.appendChild(nodes) : detail.insertAfter(nodes, before);

    if (!paths.isEmpty())
    {
        QDomElement records = m_doc->createElement(QStringLiteral("iPaths"));
        for (const VContourPath &path : paths)
        {
            QDomElement record = m_doc->createElement(QStringLiteral("record"));
            record.setAttribute(VAbstractPattern::AttrPath, WritePath(path));
            records.appendChild(record);
        }
        detail.appendChild(records);
    }

    m_edit.Block(VAbstractPattern::TagDetails).appendChild(detail);
    return id;
}

//---------------------------------------------------------------------------------------------------------------------
void VContourEdit::ReplaceContour(const VContourItems &items, const QVector<VContourPath> &extraPaths)
{
    const QDomElement oldNodes = m_detail.firstChildElement(VAbstractPattern::TagNodes);
    VContourItems filled = items.constFirst().model == m_items.constFirst().model ? items : Started(items);
    FillSeams(filled);
    m_detail.replaceChild(WriteNodes(filled, true), oldNodes);

    if (extraPaths.isEmpty())
    {
        return;
    }
    QDomElement records = m_detail.firstChildElement(QStringLiteral("iPaths"));
    if (records.isNull())
    {
        records = m_doc->createElement(QStringLiteral("iPaths"));
        QDomElement before = m_detail.firstChildElement(QStringLiteral("csa"));
        if (before.isNull())
        {
            before = m_detail.firstChildElement(VAbstractPattern::TagNodes);
        }
        m_detail.insertAfter(records, before);
    }
    for (const VContourPath &path : extraPaths)
    {
        QDomElement record = m_doc->createElement(QStringLiteral("record"));
        record.setAttribute(VAbstractPattern::AttrPath, WritePath(path));
        records.appendChild(record);
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VContourEdit::SetInLayout(bool inLayout)
{
    m_detail.setAttribute(QStringLiteral("inLayout"), inLayout ? trueStr : falseStr);
}

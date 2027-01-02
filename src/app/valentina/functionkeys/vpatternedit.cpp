/************************************************************************
 **
 **  @file   vpatternedit.cpp
 **  @date   January 2, 2027
 **
 **  @brief  Edits the pattern file as one undoable step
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
#include "vpatternedit.h"

#include <QRegularExpression>

#include "../ifc/ifcdef.h"
#include "../ifc/xml/vpatternblockmapper.h"
#include "../vgeometry/vabstractcurve.h"
#include "../vgeometry/vpointf.h"
#include "../vmisc/exception/vexception.h"
#include "../vmisc/vabstractapplication.h"
#include "../vpatterndb/vcontainer.h"
#include "../xml/vpattern.h"
#include "vevolution.h"

#include <QCoreApplication>
#include <QUndoStack>

namespace
{
//---------------------------------------------------------------------------------------------------------------------
auto Blocks(const VPattern *doc) -> QVector<QDomElement>
{
    QVector<QDomElement> blocks;
    QDomElement element = doc->documentElement().firstChildElement(VAbstractPattern::TagDraw);
    while (!element.isNull())
    {
        blocks.append(element);
        element = element.nextSiblingElement(VAbstractPattern::TagDraw);
    }
    return blocks;
}

//---------------------------------------------------------------------------------------------------------------------
auto CloneBlocks(const VPattern *doc) -> QVector<QDomElement>
{
    QVector<QDomElement> clones;
    const QVector<QDomElement> blocks = Blocks(doc);
    clones.reserve(blocks.size());
    for (const QDomElement &block : blocks)
    {
        clones.append(block.cloneNode(true).toElement());
    }
    return clones;
}

//---------------------------------------------------------------------------------------------------------------------
void RestoreBlocks(VPattern *doc, const QVector<QDomElement> &clones)
{
    const QVector<QDomElement> blocks = Blocks(doc);
    for (int i = 0; i < blocks.size() && i < clones.size(); ++i)
    {
        QDomNode parent = blocks.at(i).parentNode();
        const QDomNode copy = clones.at(i).cloneNode(true);
        parent.replaceChild(copy, blocks.at(i));
        doc->PatternBlockMapper()->SetElement(copy.toElement().attribute(AttrName), copy.toElement());
    }
    doc->RefreshElementIdCache();
}

//---------------------------------------------------------------------------------------------------------------------
auto IncrementsTag(const VPattern *doc) -> QDomElement
{
    return doc->documentElement().firstChildElement(VAbstractPattern::TagIncrements);
}

//---------------------------------------------------------------------------------------------------------------------
auto FindIncrement(const VPattern *doc, const QString &name) -> QDomElement
{
    QDomElement element = IncrementsTag(doc).firstChildElement(VAbstractPattern::TagIncrement);
    while (!element.isNull())
    {
        if (element.attribute(AttrName) == name)
        {
            return element;
        }
        element = element.nextSiblingElement(VAbstractPattern::TagIncrement);
    }
    return {};
}

//---------------------------------------------------------------------------------------------------------------------
void WriteIncrement(VPattern *doc, const QString &name, const std::optional<VIncrementState> &state, bool first = false)
{
    QDomElement parent = IncrementsTag(doc);
    if (parent.isNull())
    {
        throw VException(QCoreApplication::translate("VPatternEdit", "Het patroon heeft geen variabelentabel."));
    }

    QDomElement element = FindIncrement(doc, name);
    if (!state.has_value())
    {
        if (!element.isNull())
        {
            parent.removeChild(element);
        }
        return;
    }

    if (element.isNull())
    {
        element = doc->createElement(VAbstractPattern::TagIncrement);
        element.setAttribute(AttrName, name);
        first ? parent.insertBefore(element, parent.firstChild()) : parent.appendChild(element);
    }
    element.setAttribute(VAbstractPattern::AttrFormula, state->first);
    element.setAttribute(AttrDescription, state->second);
}

//---------------------------------------------------------------------------------------------------------------------
void CollectAttributes(const QDomElement &element, const std::function<bool(const QString &)> &visitor, bool &found)
{
    if (found)
    {
        return;
    }
    const QDomNamedNodeMap attributes = element.attributes();
    for (int i = 0; i < attributes.count(); ++i)
    {
        if (visitor(attributes.item(i).nodeValue()))
        {
            found = true;
            return;
        }
    }
    QDomElement child = element.firstChildElement();
    while (!child.isNull() && !found)
    {
        CollectAttributes(child, visitor, found);
        child = child.nextSiblingElement();
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto AddTerm(const QString &formula, const QString &term) -> QString
{
    bool okLeft = false;
    bool okRight = false;
    const qreal left = formula.toDouble(&okLeft);
    const qreal right = term.toDouble(&okRight);
    if (okLeft && okRight)
    {
        return QString::number(left + right, 'g', 12);
    }
    if (okRight && qFuzzyIsNull(right))
    {
        return formula;
    }
    return okLeft && qFuzzyIsNull(left) ? term : QStringLiteral("%1 + %2").arg(formula, term);
}
} // namespace

//---------------------------------------------------------------------------------------------------------------------
VPatternEditCommand::VPatternEditCommand(VPattern *doc,
                                         const QString &text,
                                         QVector<QDomElement> before,
                                         QVector<QDomElement> after,
                                         const VIncrementStates &incrementsBefore,
                                         const VIncrementStates &incrementsAfter)
  : VUndoCommand(doc),
    m_pattern(doc),
    m_before(std::move(before)),
    m_after(std::move(after))
{
    setText(text);

    const auto Compare = [this, &incrementsBefore, &incrementsAfter](const QString &name)
    {
        const auto Value = [&name](const VIncrementStates &states) -> std::optional<VIncrementState>
        { return states.contains(name) ? std::optional<VIncrementState>(states.value(name)) : std::nullopt; };

        if (const auto oldValue = Value(incrementsBefore), newValue = Value(incrementsAfter); oldValue != newValue)
        {
            m_incrementsBefore.insert(name, oldValue);
            m_incrementsAfter.insert(name, newValue);
        }
    };

    for (auto i = incrementsBefore.cbegin(); i != incrementsBefore.cend(); ++i)
    {
        Compare(i.key());
    }
    for (auto i = incrementsAfter.cbegin(); i != incrementsAfter.cend(); ++i)
    {
        Compare(i.key());
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEditCommand::undo()
{
    for (auto i = m_incrementsBefore.cbegin(); i != m_incrementsBefore.cend(); ++i)
    {
        WriteIncrement(m_pattern, i.key(), i.value(), i.key() == VEvolution::SizeVariable());
    }
    RestoreBlocks(m_pattern, m_before);
    m_pattern->NeedFullParsing();
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEditCommand::redo()
{
    if (!RedoFlag())
    {
        // The edit is already in the document and parsed.
        SetRedoFlag(true);
        return;
    }

    for (auto i = m_incrementsAfter.cbegin(); i != m_incrementsAfter.cend(); ++i)
    {
        WriteIncrement(m_pattern, i.key(), i.value(), i.key() == VEvolution::SizeVariable());
    }
    RestoreBlocks(m_pattern, m_after);
    m_pattern->NeedFullParsing();
}

//---------------------------------------------------------------------------------------------------------------------
VPatternEdit::VPatternEdit(VPattern *doc, VContainer *data)
  : m_doc(doc),
    m_data(data)
{
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEdit::Begin()
{
    m_before = CloneBlocks(m_doc);
    m_incrementsBefore = Increments(m_doc);
    m_names.clear();
    m_newPoints.clear();
    m_helpers = false;
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEdit::Rollback()
{
    const VIncrementStates current = Increments(m_doc);
    for (auto i = current.cbegin(); i != current.cend(); ++i)
    {
        if (!m_incrementsBefore.contains(i.key()))
        {
            WriteIncrement(m_doc, i.key(), std::nullopt);
        }
    }
    for (auto i = m_incrementsBefore.cbegin(); i != m_incrementsBefore.cend(); ++i)
    {
        if (current.value(i.key()) != i.value() || !current.contains(i.key()))
        {
            WriteIncrement(m_doc, i.key(), i.value(), i.key() == VEvolution::SizeVariable());
        }
    }
    RestoreBlocks(m_doc, m_before);
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEdit::Commit(const QString &text)
{
    VAbstractApplication::VApp()->getUndoStack()->push(
        new VPatternEditCommand(m_doc, text, m_before, CloneBlocks(m_doc), m_incrementsBefore, Increments(m_doc)));
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Block(const QString &tag) const -> QDomElement
{
    QDomElement element;
    if (!m_doc->GetActivNodeElement(tag, element))
    {
        throw VException(QCoreApplication::translate("VPatternEdit", "Er is geen actief patroonblok."));
    }
    return element;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Calculation() const -> QDomElement
{
    return Block(VAbstractPattern::TagCalculation);
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Find(quint32 id) const -> QDomElement
{
    QDomElement element = Calculation().firstChildElement();
    while (!element.isNull())
    {
        if (element.attribute(VDomDocument::AttrId).toUInt() == id)
        {
            return element;
        }
        element = element.nextSiblingElement();
    }
    return {};
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::NextId() const -> quint32
{
    return m_data->getNextId();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::NextName() -> QString
{
    static const QRegularExpression digits(QStringLiteral("\\d+$"));
    QString prefix = m_doc->GenerateLabel(LabelType::NewLabel);
    prefix.remove(digits);
    for (int i = 1;; ++i)
    {
        const QString name = prefix + QString::number(i);
        if (m_data->IsUnique(name) && !m_names.contains(name))
        {
            m_names.insert(name);
            return name;
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::FreeName(const QString &wanted) -> QString
{
    QString name = wanted;
    for (int i = 1; !m_data->IsUnique(name) || m_names.contains(name); ++i)
    {
        name = wanted + QString::number(i);
    }
    m_names.insert(name);
    return name;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::BasePoint() const -> quint32
{
    QDomElement element = Calculation().firstChildElement(VAbstractPattern::TagPoint);
    while (!element.isNull())
    {
        if (element.attribute(AttrType) == QLatin1String("single"))
        {
            return element.attribute(VDomDocument::AttrId).toUInt();
        }
        element = element.nextSiblingElement(VAbstractPattern::TagPoint);
    }
    throw VException(QCoreApplication::translate("VPatternEdit", "Het patroonblok heeft geen basispunt."));
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::PointName(quint32 id) const -> QString
{
    return m_newPoints.contains(id) ? m_newPoints.value(id) : m_data->GetGObject(id)->name();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::NewPoint(const QString &type, const QString &name) -> QDomElement
{
    QDomElement element = m_doc->createElement(VAbstractPattern::TagPoint);
    element.setAttribute(VDomDocument::AttrId, NextId());
    element.setAttribute(AttrType, type);
    element.setAttribute(AttrName, name.isEmpty() ? NextName() : name);
    m_newPoints.insert(element.attribute(VDomDocument::AttrId).toUInt(), element.attribute(AttrName));
    element.setAttribute(AttrMx, QStringLiteral("0.13"));
    element.setAttribute(AttrMy, QStringLiteral("0.26"));
    element.setAttribute(AttrShowLabel, m_helpers ? falseStr : trueStr);
    return element;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::OffsetLength(const QString &dx, const QString &dy) -> QString
{
    return QStringLiteral("sqrt((%1)^2+(%2)^2)").arg(dx, dy);
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::OffsetAngle(const QString &dx, const QString &dy) -> QString
{
    return QStringLiteral("radTodeg(atan2(%2;%1))").arg(dx, dy);
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::ParseOffset(const QString &length, QString &dx, QString &dy) -> bool
{
    static const QRegularExpression re(QStringLiteral("^sqrt\\(\\((.+)\\)\\^2\\+\\((.+)\\)\\^2\\)$"));
    const QRegularExpressionMatch match = re.match(length);
    if (!match.hasMatch())
    {
        return false;
    }
    dx = match.captured(1);
    dy = match.captured(2);
    return true;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::EndLine(quint32 base, const QString &length, const QString &angle, const QString &typeLine)
    -> quint32
{
    QDomElement element = NewPoint(QStringLiteral("endLine"));
    element.setAttribute(AttrTypeLine, typeLine);
    element.setAttribute(AttrLineColor, ColorBlack);
    element.setAttribute(AttrBasePoint, base);
    element.setAttribute(AttrLength, length);
    element.setAttribute(AttrAngle, angle);
    Calculation().appendChild(element);
    return element.attribute(VDomDocument::AttrId).toUInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Offset(quint32 base, const QString &dx, const QString &dy, const QString &name) -> quint32
{
    const quint32 id = EndLine(base, OffsetLength(dx, dy), OffsetAngle(dx, dy));
    if (!name.isEmpty())
    {
        m_newPoints.insert(id, FreeName(name));
        Find(id).setAttribute(AttrName, m_newPoints.value(id));
    }
    return id;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::AlongLine(quint32 p1, quint32 p2, const QString &length) -> quint32
{
    QDomElement element = NewPoint(QStringLiteral("alongLine"));
    element.setAttribute(AttrTypeLine, TypeLineNone);
    element.setAttribute(AttrLineColor, ColorBlack);
    element.setAttribute(AttrFirstPoint, p1);
    element.setAttribute(AttrSecondPoint, p2);
    element.setAttribute(AttrLength, length);
    Calculation().appendChild(element);
    return element.attribute(VDomDocument::AttrId).toUInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Normal(quint32 p1, quint32 p2, const QString &length, int angle) -> quint32
{
    QDomElement element = NewPoint(QStringLiteral("normal"));
    element.setAttribute(AttrTypeLine, TypeLineNone);
    element.setAttribute(AttrLineColor, ColorBlack);
    element.setAttribute(AttrFirstPoint, p1);
    element.setAttribute(AttrSecondPoint, p2);
    element.setAttribute(AttrLength, length);
    element.setAttribute(AttrAngle, angle);
    Calculation().appendChild(element);
    return element.attribute(VDomDocument::AttrId).toUInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::LineIntersect(quint32 a1, quint32 a2, quint32 b1, quint32 b2) -> quint32
{
    QDomElement element = NewPoint(QStringLiteral("lineIntersect"));
    element.setAttribute(AttrP1Line1, a1);
    element.setAttribute(AttrP2Line1, a2);
    element.setAttribute(AttrP1Line2, b1);
    element.setAttribute(AttrP2Line2, b2);
    Calculation().appendChild(element);
    return element.attribute(VDomDocument::AttrId).toUInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::LineIntersectAxis(quint32 base, quint32 p1, quint32 p2, const QString &angle) -> quint32
{
    QDomElement element = NewPoint(QStringLiteral("lineIntersectAxis"));
    element.setAttribute(AttrTypeLine, TypeLineNone);
    element.setAttribute(AttrLineColor, ColorBlack);
    element.setAttribute(AttrBasePoint, base);
    element.setAttribute(AttrP1Line, p1);
    element.setAttribute(AttrP2Line, p2);
    element.setAttribute(AttrAngle, angle);
    Calculation().appendChild(element);
    return element.attribute(VDomDocument::AttrId).toUInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::CurveIntersectAxis(quint32 curve, quint32 base, const QString &angle) -> quint32
{
    QDomElement element = NewPoint(QStringLiteral("curveIntersectAxis"));
    element.setAttribute(AttrTypeLine, TypeLineNone);
    element.setAttribute(AttrLineColor, ColorBlack);
    element.setAttribute(AttrBasePoint, base);
    element.setAttribute(AttrCurve, curve);
    element.setAttribute(AttrAngle, angle);
    element.setAttribute(AttrSegment1Id, NextId());
    element.setAttribute(AttrSegment2Id, NextId());
    Calculation().appendChild(element);
    return element.attribute(VDomDocument::AttrId).toUInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Height(quint32 base, quint32 p1, quint32 p2) -> quint32
{
    QDomElement element = NewPoint(QStringLiteral("height"));
    element.setAttribute(AttrTypeLine, TypeLineLine);
    element.setAttribute(AttrLineColor, ColorBlack);
    element.setAttribute(AttrBasePoint, base);
    element.setAttribute(AttrP1Line, p1);
    element.setAttribute(AttrP2Line, p2);
    Calculation().appendChild(element);
    return element.attribute(VDomDocument::AttrId).toUInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Arc(quint32 center, const QString &radius, const QString &angle1, const QString &angle2) -> quint32
{
    QDomElement element = m_doc->createElement(VAbstractPattern::TagArc);
    const quint32 id = NextId();
    element.setAttribute(VDomDocument::AttrId, id);
    element.setAttribute(AttrType, QStringLiteral("simple"));
    element.setAttribute(AttrCenter, center);
    element.setAttribute(AttrRadius, radius);
    element.setAttribute(AttrAngle1, angle1);
    element.setAttribute(AttrAngle2, angle2);
    element.setAttribute(AttrColor, ColorBlack);
    element.setAttribute(AttrPenStyle, TypeLineLine);
    element.setAttribute(AttrAScale, QStringLiteral("0"));
    Calculation().appendChild(element);
    return id;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::ParallelCurve(quint32 curve, const QString &width) -> quint32
{
    QDomElement element = m_doc->createElement(VAbstractPattern::TagSpline);
    const quint32 id = NextId();
    element.setAttribute(VDomDocument::AttrId, id);
    element.setAttribute(AttrType, QStringLiteral("parallelCurve"));
    element.setAttribute(AttrCurve, curve);
    element.setAttribute(AttrWidth, width);
    element.setAttribute(AttrName, FreeName(QStringLiteral("parallel%1").arg(id)));
    element.setAttribute(AttrColor, ColorBlack);
    element.setAttribute(AttrPenStyle, TypeLineLine);
    element.setAttribute(AttrAScale, QStringLiteral("0"));
    Calculation().appendChild(element);
    return id;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Line(quint32 p1, quint32 p2, const QString &typeLine) -> quint32
{
    QDomElement element = m_doc->createElement(VDomDocument::TagLine);
    const quint32 id = NextId();
    element.setAttribute(VDomDocument::AttrId, id);
    element.setAttribute(AttrFirstPoint, p1);
    element.setAttribute(AttrSecondPoint, p2);
    element.setAttribute(AttrTypeLine, typeLine);
    element.setAttribute(AttrLineColor, ColorBlack);
    Calculation().appendChild(element);
    return id;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::SplinePath(const QVector<VSplineNode> &nodes) -> quint32
{
    QDomElement element = m_doc->createElement(VAbstractPattern::TagSpline);
    const quint32 id = NextId();
    const bool simple = nodes.size() == 2;
    element.setAttribute(VDomDocument::AttrId, id);
    element.setAttribute(AttrType, simple ? QStringLiteral("simpleInteractive") : QStringLiteral("pathInteractive"));
    element.setAttribute(AttrColor, ColorBlack);
    element.setAttribute(AttrPenStyle, TypeLineLine);
    element.setAttribute(AttrAScale, QStringLiteral("0"));
    if (simple)
    {
        element.setAttribute(AttrPoint1, nodes.constFirst().point);
        element.setAttribute(AttrPoint4, nodes.constLast().point);
        element.setAttribute(AttrAngle1, nodes.constFirst().angle2);
        element.setAttribute(AttrLength1, nodes.constFirst().length2);
        element.setAttribute(AttrAngle2, nodes.constLast().angle1);
        element.setAttribute(AttrLength2, nodes.constLast().length1);
    }
    else
    {
        for (const VSplineNode &node : nodes)
        {
            QDomElement point = m_doc->createElement(TagPathPoint);
            point.setAttribute(AttrPSpline, node.point);
            point.setAttribute(AttrAngle1, node.angle1);
            point.setAttribute(AttrLength1, node.length1);
            point.setAttribute(AttrAngle2, node.angle2);
            point.setAttribute(AttrLength2, node.length2);
            element.appendChild(point);
        }
    }
    Calculation().appendChild(element);
    return id;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::CutCurve(quint32 curve, const QString &length) -> quint32
{
    const QSharedPointer<VGObject> object = m_data->GetGObject(curve);
    QString type;
    QString attribute;
    switch (object->getType())
    {
        case GOType::Spline:
        case GOType::CubicBezier:
            type = QStringLiteral("cutSpline");
            attribute = QStringLiteral("spline");
            break;
        case GOType::SplinePath:
        case GOType::CubicBezierPath:
            type = QStringLiteral("cutSplinePath");
            attribute = QStringLiteral("splinePath");
            break;
        case GOType::Arc:
        case GOType::EllipticalArc:
            type = QStringLiteral("cutArc");
            attribute = AttrArc;
            break;
        case GOType::Point:
        case GOType::PlaceLabel:
        case GOType::Unknown:
        default:
            throw VException(QCoreApplication::translate("VPatternEdit", "Kies een curve."));
    }

    QDomElement element = NewPoint(type);
    element.setAttribute(attribute, curve);
    element.setAttribute(AttrLength, length);
    element.setAttribute(AttrSegment1Id, NextId());
    element.setAttribute(AttrSegment2Id, NextId());
    Calculation().appendChild(element);
    return element.attribute(VDomDocument::AttrId).toUInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::ObjectName(quint32 id) const -> QString
{
    if (m_newPoints.contains(id))
    {
        return m_newPoints.value(id); // not parsed yet
    }
    const QSharedPointer<VGObject> object = m_data->GetGObject(id);
    if (object->getType() == GOType::Point)
    {
        return object->name();
    }
    const auto curve = qSharedPointerDynamicCast<VAbstractCurve>(object);
    return curve.isNull() ? object->name() : curve->HeadlessName();
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Operation(const QString &type,
                             const QVector<quint32> &objects,
                             const QMap<QString, QString> &attributes,
                             quint32 *operationId) -> QHash<quint32, quint32>
{
    QHash<quint32, quint32> ids;
    if (objects.isEmpty())
    {
        throw VException(QCoreApplication::translate("VPatternEdit", "Kies minstens één object."));
    }

    QDomElement element = m_doc->createElement(VAbstractPattern::TagOperation);
    const quint32 id = NextId();
    element.setAttribute(VDomDocument::AttrId, id);
    element.setAttribute(AttrType, type);
    for (auto i = attributes.cbegin(); i != attributes.cend(); ++i)
    {
        element.setAttribute(i.key(), i.value());
    }

    // Curve names get a head (Spl_, Arc_) later. Only a suffix that is free for every object keeps the names unique.
    const QStringList used = m_data->AllUniqueNames();
    QString suffix;
    for (int i = 1;; ++i)
    {
        suffix = QStringLiteral("_k%1").arg(i);
        bool free = true;
        for (const quint32 object : objects)
        {
            const QString name = ObjectName(object) + suffix;
            for (const QString &usedName : used)
            {
                if (usedName == name || usedName.endsWith(QChar('_') + name))
                {
                    free = false;
                    break;
                }
            }
            free = free && !m_names.contains(name);
        }
        if (free)
        {
            break;
        }
    }

    QDomElement source = m_doc->createElement(QStringLiteral("source"));
    QDomElement destination = m_doc->createElement(QStringLiteral("destination"));
    for (const quint32 object : objects)
    {
        const QString name = ObjectName(object) + suffix;
        m_names.insert(name);

        QDomElement item = m_doc->createElement(AttrItem);
        item.setAttribute(AttrIdObject, object);
        item.setAttribute(AttrName, name);
        source.appendChild(item);

        const quint32 newId = NextId();
        ids.insert(object, newId);
        m_newPoints.insert(newId, name);
        QDomElement result = m_doc->createElement(AttrItem);
        result.setAttribute(AttrIdObject, newId);
        if (m_newPoints.contains(object) || m_data->GetGObject(object)->getType() == GOType::Point)
        {
            result.setAttribute(AttrMx, QStringLiteral("0.13"));
            result.setAttribute(AttrMy, QStringLiteral("0.26"));
            result.setAttribute(AttrShowLabel, m_helpers ? falseStr : trueStr);
        }
        destination.appendChild(result);
    }
    element.appendChild(source);
    element.appendChild(destination);
    Calculation().appendChild(element);
    if (operationId != nullptr)
    {
        *operationId = id;
    }
    return ids;
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::UsesText(const QString &text) const -> bool
{
    const QRegularExpression re(QStringLiteral("\\b%1\\b").arg(QRegularExpression::escape(text)),
                                QRegularExpression::UseUnicodePropertiesOption);
    bool found = false;
    CollectAttributes(
        m_doc->documentElement(),
        [&text, &re](const QString &value) { return value.contains(text) && value.contains(re); },
        found);
    return found;
}

//---------------------------------------------------------------------------------------------------------------------
/**
 * @brief Gives the construction of a point a new id and puts an offset point with the old id behind it.
 *
 * Everything that refers to the point by id or by name keeps working, and the point keeps following the measurements.
 */
auto VPatternEdit::Wrap(quint32 id) -> QDomElement
{
    const QString name = m_data->GeometricObject<VPointF>(id)->name();
    QDomElement calculation = Calculation();

    QDomElement element = m_doc->createElement(VAbstractPattern::TagPoint);
    element.setAttribute(VDomDocument::AttrId, id);
    element.setAttribute(AttrType, QStringLiteral("endLine"));
    element.setAttribute(AttrName, name);
    element.setAttribute(AttrTypeLine, TypeLineNone);
    element.setAttribute(AttrLineColor, ColorBlack);
    element.setAttribute(AttrLength, OffsetLength(QStringLiteral("0"), QStringLiteral("0")));
    element.setAttribute(AttrAngle, OffsetAngle(QStringLiteral("0"), QStringLiteral("0")));
    element.setAttribute(AttrMx, QStringLiteral("0.13"));
    element.setAttribute(AttrMy, QStringLiteral("0.26"));
    element.setAttribute(AttrShowLabel, trueStr);

    const quint32 constructionId = NextId();
    const QString constructionName = FreeName(name + QStringLiteral("_0"));
    element.setAttribute(AttrBasePoint, constructionId);

    if (QDomElement construction = Find(id); !construction.isNull())
    {
        for (const QString &attribute : {AttrMx, AttrMy, AttrShowLabel, AttrNotes})
        {
            if (construction.hasAttribute(attribute))
            {
                element.setAttribute(attribute, construction.attribute(attribute));
            }
        }
        construction.setAttribute(VDomDocument::AttrId, constructionId);
        construction.setAttribute(AttrName, constructionName);
        construction.setAttribute(AttrShowLabel, falseStr);
        calculation.insertAfter(element, construction);

        // The visible line and the variables Line_X_Y belong to the point that was on the end of the line.
        const QString typeLine = construction.attribute(AttrTypeLine, TypeLineNone);
        const QString color = construction.attribute(AttrLineColor, ColorBlack);
        if (construction.hasAttribute(AttrTypeLine))
        {
            construction.setAttribute(AttrTypeLine, TypeLineNone);
        }

        QDomElement last = element;
        bool visible = typeLine != TypeLineNone;
        for (const QString &attribute : {AttrBasePoint, AttrFirstPoint, AttrSecondPoint, AttrThirdPoint})
        {
            const quint32 parent = construction.attribute(attribute).toUInt();
            if (parent == NULL_ID)
            {
                continue;
            }
            const QString parentName = m_data->GeometricObject<VPointF>(parent)->name();
            const auto AddLine = [this, &calculation, &last, &color](quint32 p1, quint32 p2, const QString &type)
            {
                QDomElement line = m_doc->createElement(VDomDocument::TagLine);
                line.setAttribute(VDomDocument::AttrId, NextId());
                line.setAttribute(AttrFirstPoint, p1);
                line.setAttribute(AttrSecondPoint, p2);
                line.setAttribute(AttrTypeLine, type);
                line.setAttribute(AttrLineColor, color);
                calculation.insertAfter(line, last);
                last = line;
            };

            const QString forward = QStringLiteral("Line_%1_%2").arg(parentName, name);
            const QString backward = QStringLiteral("Line_%1_%2").arg(name, parentName);
            if (visible || UsesText(forward) || UsesText(QStringLiteral("Angle") + forward))
            {
                AddLine(parent, id, visible ? typeLine : TypeLineNone);
                visible = false;
            }
            if (UsesText(backward) || UsesText(QStringLiteral("Angle") + backward))
            {
                AddLine(id, parent, TypeLineNone);
            }
        }
        return element;
    }

    // The point belongs to another tool: true darts or the result of an operation.
    QDomElement tool = calculation.firstChildElement();
    while (!tool.isNull())
    {
        for (const auto &attributes : {qMakePair(AttrPoint1, AttrName1), qMakePair(AttrPoint2, AttrName2)})
        {
            if (tool.attribute(AttrType) == QLatin1String("trueDarts")
                && tool.attribute(attributes.first).toUInt() == id)
            {
                tool.setAttribute(attributes.first, constructionId);
                tool.setAttribute(attributes.second, constructionName);
                calculation.insertAfter(element, tool);
                return element;
            }
        }

        if (tool.tagName() == VAbstractPattern::TagOperation)
        {
            QDomElement source = tool.firstChildElement(QStringLiteral("source")).firstChildElement(AttrItem);
            QDomElement destination = tool.firstChildElement(QStringLiteral("destination")).firstChildElement(AttrItem);
            while (!source.isNull() && !destination.isNull())
            {
                if (destination.attribute(AttrIdObject).toUInt() == id)
                {
                    destination.setAttribute(AttrIdObject, constructionId);
                    destination.setAttribute(AttrShowLabel, falseStr);
                    source.setAttribute(AttrName, constructionName);
                    calculation.insertAfter(element, tool);
                    return element;
                }
                source = source.nextSiblingElement(AttrItem);
                destination = destination.nextSiblingElement(AttrItem);
            }
        }
        tool = tool.nextSiblingElement();
    }

    throw VException(QCoreApplication::translate("VPatternEdit", "Punt %1 staat niet in dit patroonblok.").arg(name));
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEdit::Shift(quint32 id, const QString &dx, const QString &dy)
{
    QDomElement element = Find(id);
    QString oldX;
    QString oldY;
    if (element.isNull() || element.attribute(AttrType) != QLatin1String("endLine")
        || !ParseOffset(element.attribute(AttrLength), oldX, oldY))
    {
        element = Wrap(id);
        oldX = QStringLiteral("0");
        oldY = QStringLiteral("0");
    }

    // "1 + #gx_5" plus a number: keep the rule at the end and add up the numbers in front of it.
    const auto Sum = [](const QString &formula, const QString &term) -> QString
    {
        static const QRegularExpression rule(QStringLiteral("^(.*?)(?: \\+ )?(#g[xy]_\\d+)$"));
        if (const QRegularExpressionMatch match = rule.match(formula); match.hasMatch())
        {
            const QString number = match.captured(1).isEmpty() ? QStringLiteral("0") : match.captured(1);
            return AddTerm(AddTerm(number, term), match.captured(2));
        }
        return AddTerm(formula, term);
    };

    const QString newX = Sum(oldX, dx);
    const QString newY = Sum(oldY, dy);
    element.setAttribute(AttrLength, OffsetLength(newX, newY));
    element.setAttribute(AttrAngle, OffsetAngle(newX, newY));
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEdit::Grade(quint32 id)
{
    const QString x = VEvolution::RuleVariable(id, true);
    const QDomElement element = Find(id);
    if (!element.isNull() && element.attribute(AttrLength).contains(x + QChar(')')))
    {
        return;
    }
    Shift(id, x, VEvolution::RuleVariable(id, false));
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEdit::RemoveLine(quint32 p1, quint32 p2)
{
    QDomElement calculation = Calculation();
    QDomElement element = calculation.firstChildElement(VDomDocument::TagLine);
    while (!element.isNull())
    {
        const QDomElement next = element.nextSiblingElement(VDomDocument::TagLine);
        const quint32 first = element.attribute(AttrFirstPoint).toUInt();
        const quint32 second = element.attribute(AttrSecondPoint).toUInt();
        if ((first == p1 && second == p2) || (first == p2 && second == p1))
        {
            // Formulas may use the length of this line. Hide it instead of deleting it.
            element.setAttribute(AttrTypeLine, TypeLineNone);
        }
        element = next;
    }

    const auto HidePointLine = [this](quint32 parent, quint32 id)
    {
        QDomElement point = Find(id);
        if (!point.isNull() && point.hasAttribute(AttrTypeLine)
            && (point.attribute(AttrBasePoint).toUInt() == parent || point.attribute(AttrFirstPoint).toUInt() == parent))
        {
            point.setAttribute(AttrTypeLine, TypeLineNone);
        }
    };
    HidePointLine(p1, p2);
    HidePointLine(p2, p1);
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEdit::HideCurves(const QVector<quint32> &curves)
{
    const QString name = QCoreApplication::translate("VPatternEdit", "Vervangen lijnen");
    QDomElement groups = m_doc->CreateGroups();
    QDomElement group = groups.firstChildElement(VAbstractPattern::TagGroup);
    while (!group.isNull() && group.attribute(AttrName) != name)
    {
        group = group.nextSiblingElement(VAbstractPattern::TagGroup);
    }
    if (group.isNull())
    {
        group = m_doc->createElement(VAbstractPattern::TagGroup);
        group.setAttribute(VDomDocument::AttrId, NextId());
        group.setAttribute(AttrName, name);
        groups.appendChild(group);
    }
    group.setAttribute(VAbstractPattern::AttrVisible, falseStr);
    for (const quint32 curve : curves)
    {
        QDomElement item = m_doc->createElement(VAbstractPattern::TagGroupItem);
        // Curves of an operation belong to the tool of that operation.
        const QDomElement element = Find(curve);
        const quint32 tool = element.isNull() ? curve : element.attribute(VDomDocument::AttrId).toUInt();
        item.setAttribute(VAbstractPattern::AttrTool, tool);
        if (tool != curve)
        {
            item.setAttribute(VAbstractPattern::AttrObject, curve);
        }
        group.appendChild(item);
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEdit::SetIncrement(const QString &name, const QString &formula, const QString &description, bool first)
{
    WriteIncrement(m_doc, name, VIncrementState(formula, description), first);
}

//---------------------------------------------------------------------------------------------------------------------
void VPatternEdit::RemoveIncrement(const QString &name)
{
    WriteIncrement(m_doc, name, std::nullopt);
}

//---------------------------------------------------------------------------------------------------------------------
auto VPatternEdit::Increments(const VPattern *doc) -> VIncrementStates
{
    VIncrementStates states;
    QDomElement element = IncrementsTag(doc).firstChildElement(VAbstractPattern::TagIncrement);
    while (!element.isNull())
    {
        states.insert(element.attribute(AttrName),
                      VIncrementState(element.attribute(VAbstractPattern::AttrFormula),
                                      element.attribute(AttrDescription)));
        element = element.nextSiblingElement(VAbstractPattern::TagIncrement);
    }
    return states;
}

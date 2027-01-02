/************************************************************************
 **
 **  @file   vpatternedit.h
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
#ifndef VPATTERNEDIT_H
#define VPATTERNEDIT_H

#include <functional>
#include <optional>
#include <QDomElement>
#include <QHash>
#include <QMap>
#include <QPair>
#include <QPointF>
#include <QSet>
#include <QStringList>
#include <QVector>

#include "../vtools/undocommands/vundocommand.h"

class VPattern;
class VContainer;

using VIncrementState = QPair<QString, QString>; // formula and description
using VIncrementStates = QMap<QString, VIncrementState>;

/**
 * @brief The VPatternEditCommand class restores the pattern blocks and the changed increments.
 *
 * Only blocks and increments are restored. The header is edited outside of the undo stack, and an undo must not revert
 * such a change.
 */
class VPatternEditCommand final : public VUndoCommand
{
    Q_OBJECT // NOLINT

public:
    VPatternEditCommand(VPattern *doc,
                        const QString &text,
                        QVector<QDomElement> before,
                        QVector<QDomElement> after,
                        const VIncrementStates &incrementsBefore,
                        const VIncrementStates &incrementsAfter);
    ~VPatternEditCommand() override = default;

    void undo() override;
    void redo() override;

private:
    Q_DISABLE_COPY_MOVE(VPatternEditCommand) // NOLINT

    VPattern *m_pattern;
    QVector<QDomElement> m_before;
    QVector<QDomElement> m_after;
    QMap<QString, std::optional<VIncrementState>> m_incrementsBefore{};
    QMap<QString, std::optional<VIncrementState>> m_incrementsAfter{};
};

struct VSplineNode
{
    quint32 point{0};
    QString angle1{QStringLiteral("0")};
    QString angle2{QStringLiteral("0")};
    QString length1{QStringLiteral("0")};
    QString length2{QStringLiteral("0")};
};

/** @brief The VPatternEdit class writes elements to the active pattern block. */
class VPatternEdit
{
public:
    VPatternEdit(VPattern *doc, VContainer *data);

    /** @brief Hides the labels of the points that are made from now on. */
    void SetHelpers(bool helpers) { m_helpers = helpers; }

    void Begin();
    void Rollback();
    void Commit(const QString &text);

    auto Calculation() const -> QDomElement;
    auto Block(const QString &tag) const -> QDomElement;
    auto Find(quint32 id) const -> QDomElement;
    auto NextId() const -> quint32;
    auto NextName() -> QString;
    auto FreeName(const QString &wanted) -> QString;
    /** @brief Name of an existing point or of one that this edit has made. */
    auto PointName(quint32 id) const -> QString;
    auto BasePoint() const -> quint32;

    // Every function returns the id of the new object.
    auto Offset(quint32 base, const QString &dx, const QString &dy, const QString &name = QString()) -> quint32;
    auto EndLine(quint32 base,
                 const QString &length,
                 const QString &angle,
                 const QString &typeLine = QStringLiteral("none")) -> quint32;
    auto AlongLine(quint32 p1, quint32 p2, const QString &length) -> quint32;
    auto Normal(quint32 p1, quint32 p2, const QString &length, int angle) -> quint32;
    auto LineIntersect(quint32 a1, quint32 a2, quint32 b1, quint32 b2) -> quint32;
    auto LineIntersectAxis(quint32 base, quint32 p1, quint32 p2, const QString &angle) -> quint32;
    auto CurveIntersectAxis(quint32 curve, quint32 base, const QString &angle) -> quint32;
    auto Height(quint32 base, quint32 p1, quint32 p2) -> quint32;
    auto Arc(quint32 center, const QString &radius, const QString &angle1, const QString &angle2) -> quint32;
    auto ParallelCurve(quint32 curve, const QString &width) -> quint32;
    auto Line(quint32 p1, quint32 p2, const QString &typeLine = QStringLiteral("hair")) -> quint32;
    auto SplinePath(const QVector<VSplineNode> &nodes) -> quint32;
    auto CutCurve(quint32 curve, const QString &length) -> quint32;

    /** @brief Writes an operation (rotation, moving, flipping). Returns source id -> new id. */
    auto Operation(const QString &type,
                   const QVector<quint32> &objects,
                   const QMap<QString, QString> &attributes,
                   quint32 *operationId = nullptr) -> QHash<quint32, quint32>;

    /** @brief Shifts a point and keeps its construction. Objects that use the point follow it. */
    void Shift(quint32 id, const QString &dx, const QString &dy);
    /** @brief Hooks the grade rule of the point up. Does nothing when the rule is already there. */
    void Grade(quint32 id);

    void RemoveLine(quint32 p1, quint32 p2);
    /** @brief Hides curves with a visibility group. They stay in the drawing, because formulas may use them. */
    void HideCurves(const QVector<quint32> &curves);
    void SetIncrement(const QString &name, const QString &formula, const QString &description, bool first = false);
    void RemoveIncrement(const QString &name);
    static auto Increments(const VPattern *doc) -> VIncrementStates;

    static auto OffsetLength(const QString &dx, const QString &dy) -> QString;
    static auto OffsetAngle(const QString &dx, const QString &dy) -> QString;
    static auto ParseOffset(const QString &length, QString &dx, QString &dy) -> bool;

private:
    Q_DISABLE_COPY_MOVE(VPatternEdit) // NOLINT

    VPattern *m_doc;
    VContainer *m_data;
    QVector<QDomElement> m_before{};
    VIncrementStates m_incrementsBefore{};
    QSet<QString> m_names{};
    QHash<quint32, QString> m_newPoints{};
    bool m_helpers{false};

    auto NewPoint(const QString &type, const QString &name = QString()) -> QDomElement;
    auto Wrap(quint32 id) -> QDomElement;
    auto ObjectName(quint32 id) const -> QString;
    auto UsesText(const QString &text) const -> bool;
};

#endif // VPATTERNEDIT_H

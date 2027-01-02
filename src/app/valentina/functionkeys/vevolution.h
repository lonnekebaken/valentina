/************************************************************************
 **
 **  @file   vevolution.h
 **  @date   January 2, 2027
 **
 **  @brief  Size range and grade rules stored in the pattern increments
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
#ifndef VEVOLUTION_H
#define VEVOLUTION_H

#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>

/**
 * @brief The size range ("evolution") of a pattern.
 *
 * The file format has no place for a size range, so it lives in increments. That keeps old versions able to open the
 * file. The increment "#maat" holds the index of the active size. Its description holds the names and the base size.
 * A grade rule is a pair of increments whose formula selects a value by "#maat".
 */
struct VEvolution
{
    QStringList sizes{};
    int base{0};

    auto IsValid() const -> bool { return sizes.size() > 0 && base >= 0 && base < sizes.size(); }

    auto ToDescription() const -> QString;
    static auto FromDescription(const QString &text) -> VEvolution;

    /** @brief Reads size names from an evolution (.evt) or text file. A line that starts with '*' or a name that ends
     * with '*' is the base size. */
    static auto FromFile(const QString &content) -> VEvolution;

    static auto SizeVariable() -> QString;
    static auto RuleVariable(quint32 pointId, bool x) -> QString;

    /** @brief Formula that returns values[#maat]. */
    static auto RuleFormula(const QVector<qreal> &values) -> QString;
    static auto RuleDescription(const QString &pointName, bool x, const QVector<qreal> &values) -> QString;
    static auto RuleValues(const QString &description) -> QVector<qreal>;

    /** @brief Value for a size that is inserted at index: between the neighbours, or one more step at the ends. */
    static auto InsertedValue(const QVector<qreal> &values, int index) -> qreal;

    /** @brief Turns jumps between neighbouring sizes into distances from the base size and back. */
    static auto JumpsToAbsolute(const QVector<qreal> &jumps, int base) -> QVector<qreal>;
    static auto AbsoluteToJumps(const QVector<qreal> &absolute, int base) -> QVector<qreal>;

    /** @brief Rotates (degrees, counterclockwise) and mirrors a grade vector. The y axis points up. */
    static auto Transform(const QPointF &jump, qreal degrees, bool mirrorX, bool mirrorY) -> QPointF;
};

#endif // VEVOLUTION_H

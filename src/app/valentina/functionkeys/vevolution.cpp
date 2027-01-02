/************************************************************************
 **
 **  @file   vevolution.cpp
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
#include "vevolution.h"

#include <QRegularExpression>
#include <QtMath>

namespace
{
const QChar sep = QChar(';');

auto Number(qreal value) -> QString
{
    // Avoid "-0" and exponents. The formula parser of the pattern file expects the C locale.
    const qreal rounded = static_cast<qreal>(qRound64(value * 100000.0)) / 100000.0;
    return QString::number(qFuzzyIsNull(rounded) ? 0.0 : rounded, 'g', 12);
}
} // namespace

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::ToDescription() const -> QString
{
    return QStringLiteral("EVT|base=%1|%2").arg(base).arg(sizes.join(sep));
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::FromDescription(const QString &text) -> VEvolution
{
    VEvolution evolution;
    static const QRegularExpression re(QStringLiteral("^EVT\\|base=(\\d+)\\|(.+)$"));
    const QRegularExpressionMatch match = re.match(text);
    if (!match.hasMatch())
    {
        return evolution;
    }
    evolution.base = match.captured(1).toInt();
    evolution.sizes = match.captured(2).split(sep);
    return evolution;
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::FromFile(const QString &content) -> VEvolution
{
    VEvolution evolution;
    static const QRegularExpression separators(QStringLiteral("[\\s;,]+"));
    static const QRegularExpression newLine(QStringLiteral("[\\r\\n]+"));
    static const QRegularExpression comment(QStringLiteral("^\\s*(#|//)"));
    static const QRegularExpression keyword(QStringLiteral("^(alpha|numeric|evt|evolution|size|sizes|maat|maten|end)$"),
                                            QRegularExpression::CaseInsensitiveOption);

    bool hasBase = false;
    const QStringList lines = content.split(newLine);
    for (const QString &line : lines)
    {
        if (line.contains(comment))
        {
            continue;
        }

        bool nextIsBase = false;
        const QStringList words = line.split(separators);
        for (QString word : words)
        {
            if (word == QLatin1String("*"))
            {
                nextIsBase = true;
                continue;
            }
            const bool marked = word.startsWith(QChar('*')) || word.endsWith(QChar('*'));
            word.remove(QChar('*'));
            word.remove(QChar('|'));
            if (word.isEmpty() || word.contains(keyword) || evolution.sizes.contains(word))
            {
                continue;
            }
            evolution.sizes.append(word);
            if ((marked || nextIsBase) && !hasBase)
            {
                evolution.base = static_cast<int>(evolution.sizes.size()) - 1;
                hasBase = true;
            }
            nextIsBase = false;
        }
    }

    if (!hasBase)
    {
        evolution.base = static_cast<int>(evolution.sizes.size()) / 2;
    }
    return evolution;
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::SizeVariable() -> QString
{
    return QStringLiteral("#maat");
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::RuleVariable(quint32 pointId, bool x) -> QString
{
    return (x ? QStringLiteral("#gx_%1") : QStringLiteral("#gy_%1")).arg(pointId);
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::RuleFormula(const QVector<qreal> &values) -> QString
{
    if (values.isEmpty())
    {
        return QStringLiteral("0");
    }

    QString formula = Number(values.constLast());
    for (int i = static_cast<int>(values.size()) - 2; i >= 0; --i)
    {
        formula = QStringLiteral("(%1 == %2 ? %3 : %4)").arg(SizeVariable()).arg(i).arg(Number(values.at(i)), formula);
    }
    return formula;
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::RuleDescription(const QString &pointName, bool x, const QVector<qreal> &values) -> QString
{
    QStringList list;
    list.reserve(values.size());
    for (const qreal value : values)
    {
        list.append(Number(value));
    }
    return QStringLiteral("Gradatie %1 %2|%3")
        .arg(x ? QStringLiteral("X") : QStringLiteral("Y"), pointName, list.join(sep));
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::RuleValues(const QString &description) -> QVector<qreal>
{
    QVector<qreal> values;
    const auto index = description.lastIndexOf(QChar('|'));
    if (index < 0)
    {
        return values;
    }
    const QStringList list = description.mid(index + 1).split(sep);
    values.reserve(list.size());
    for (const QString &text : list)
    {
        values.append(text.toDouble());
    }
    return values;
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::InsertedValue(const QVector<qreal> &values, int index) -> qreal
{
    const int count = static_cast<int>(values.size());
    if (count == 0)
    {
        return 0;
    }
    if (count == 1)
    {
        return values.constFirst();
    }
    if (index <= 0)
    {
        return 2 * values.at(0) - values.at(1);
    }
    if (index >= count)
    {
        return 2 * values.at(count - 1) - values.at(count - 2);
    }
    return (values.at(index - 1) + values.at(index)) / 2.0;
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::JumpsToAbsolute(const QVector<qreal> &jumps, int base) -> QVector<qreal>
{
    // jumps[i] is the growth from size i - 1 to size i. The first one has no meaning.
    QVector<qreal> absolute(jumps.size());
    for (int i = base + 1; i < jumps.size(); ++i)
    {
        absolute[i] = absolute.at(i - 1) + jumps.at(i);
    }
    for (int i = base - 1; i >= 0; --i)
    {
        absolute[i] = absolute.at(i + 1) - jumps.at(i + 1);
    }
    return absolute;
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::AbsoluteToJumps(const QVector<qreal> &absolute, int base) -> QVector<qreal>
{
    Q_UNUSED(base)
    QVector<qreal> jumps(absolute.size());
    for (int i = 1; i < absolute.size(); ++i)
    {
        jumps[i] = absolute.at(i) - absolute.at(i - 1);
    }
    return jumps;
}

//---------------------------------------------------------------------------------------------------------------------
auto VEvolution::Transform(const QPointF &jump, qreal degrees, bool mirrorX, bool mirrorY) -> QPointF
{
    const qreal x = mirrorX ? -jump.x() : jump.x();
    const qreal y = mirrorY ? -jump.y() : jump.y();
    const qreal angle = qDegreesToRadians(degrees);
    return {x * qCos(angle) - y * qSin(angle), x * qSin(angle) + y * qCos(angle)};
}

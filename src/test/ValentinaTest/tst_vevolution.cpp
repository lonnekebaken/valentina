/************************************************************************
 **
 **  @file   tst_vevolution.cpp
 **  @author Valentina project
 **  @date   2 1, 2027
 **
 **  @brief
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

#include "tst_vevolution.h"

#include "../../app/valentina/functionkeys/vevolution.h"
#include "../qmuparser/qmuparser.h"

#include <QtTest>

//---------------------------------------------------------------------------------------------------------------------
TST_VEvolution::TST_VEvolution(QObject *parent)
  : QObject(parent)
{
}

//---------------------------------------------------------------------------------------------------------------------
void TST_VEvolution::ReadsFile_data() const
{
    QTest::addColumn<QString>("content");
    QTest::addColumn<QStringList>("sizes");
    QTest::addColumn<int>("base");

    const QStringList sizes{"36", "38", "40"};
    QTest::newRow("One line") << QStringLiteral("36 38* 40") << sizes << 1;
    QTest::newRow("Lines") << QStringLiteral("36\r\n38\r\n*40\r\n") << sizes << 2;
    QTest::newRow("Loose star") << QStringLiteral("* 36\n38\n40") << sizes << 0;
    QTest::newRow("No base size") << QStringLiteral("36;38;40") << sizes << 1;
    QTest::newRow("Keywords and comment") << QStringLiteral("# maten\nNUMERIC 36, 38, *40\nEND") << sizes << 2;
    QTest::newRow("Empty") << QString() << QStringList() << 0;
}

//---------------------------------------------------------------------------------------------------------------------
void TST_VEvolution::ReadsFile() const
{
    QFETCH(QString, content);
    QFETCH(QStringList, sizes);
    QFETCH(int, base);

    const VEvolution evolution = VEvolution::FromFile(content);
    QCOMPARE(evolution.sizes, sizes);
    QCOMPARE(evolution.base, base);
    QCOMPARE(evolution.IsValid(), !sizes.isEmpty());
}

//---------------------------------------------------------------------------------------------------------------------
void TST_VEvolution::DescriptionRoundTrip() const
{
    VEvolution evolution;
    evolution.sizes = QStringList{"XS", "S", "M"};
    evolution.base = 2;
    const VEvolution copy = VEvolution::FromDescription(evolution.ToDescription());
    QCOMPARE(copy.sizes, evolution.sizes);
    QCOMPARE(copy.base, evolution.base);
    QVERIFY(!VEvolution::FromDescription(QStringLiteral("Heup")).IsValid());
}

//---------------------------------------------------------------------------------------------------------------------
void TST_VEvolution::RuleFormulaSelectsTheSize() const
{
    const QVector<qreal> values{-1.25, 0, 0.3, 1.00001};
    // The bare parser does not know the '#' of an increment.
    QString formula = VEvolution::RuleFormula(values);
    formula.replace(VEvolution::SizeVariable(), QStringLiteral("size"));
    for (int i = 0; i < values.size(); ++i)
    {
        qreal size = i;
        try
        {
            qmu::QmuParser parser;
            parser.DefineVar(QStringLiteral("size"), &size);
            parser.SetExpr(formula);
            QVERIFY(qAbs(parser.Eval() - values.at(i)) < 0.000001);
        }
        catch (const qmu::QmuParserError &error)
        {
            QFAIL(qUtf8Printable(error.GetMsg()));
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
void TST_VEvolution::RuleValuesRoundTrip() const
{
    const QVector<qreal> values{-0.5, 0, 0.75};
    QCOMPARE(VEvolution::RuleValues(VEvolution::RuleDescription(QStringLiteral("A1"), true, values)), values);
}

//---------------------------------------------------------------------------------------------------------------------
void TST_VEvolution::JumpsRoundTrip() const
{
    const QVector<qreal> jumps{0, 1, 2, 3};
    const QVector<qreal> absolute = VEvolution::JumpsToAbsolute(jumps, 2);
    QCOMPARE(absolute, (QVector<qreal>{-3, -2, 0, 3}));
    QCOMPARE(VEvolution::AbsoluteToJumps(absolute, 2), jumps);
}

//---------------------------------------------------------------------------------------------------------------------
void TST_VEvolution::InsertedValueFollowsTheRange() const
{
    const QVector<qreal> values{-1, 0, 2};
    QCOMPARE(VEvolution::InsertedValue(values, 0), -2.0);
    QCOMPARE(VEvolution::InsertedValue(values, 2), 1.0);
    QCOMPARE(VEvolution::InsertedValue(values, 3), 4.0);
}

//---------------------------------------------------------------------------------------------------------------------
void TST_VEvolution::TransformTurnsAndMirrors() const
{
    const QPointF turned = VEvolution::Transform(QPointF(1, 0), 90, false, false);
    QVERIFY(qAbs(turned.x()) < 0.000001);
    QVERIFY(qAbs(turned.y() - 1) < 0.000001);
    QCOMPARE(VEvolution::Transform(QPointF(1, 2), 0, true, false), QPointF(-1, 2));
}

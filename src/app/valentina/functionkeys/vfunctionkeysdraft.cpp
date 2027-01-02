/************************************************************************
 **
 **  @file   vfunctionkeysdraft.cpp
 **  @date   January 2, 2027
 **
 **  @brief  Function keys F1 - F3: draft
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
#include "vfunctionkeys.h"

#include <QFile>
#include <QLineF>
#include <QMessageBox>
#include <QRegularExpression>
#include <QtMath>

#include "../ifc/ifcdef.h"
#include "../vgeometry/vabstractcurve.h"
#include "../vgeometry/vpointf.h"
#include "../vgeometry/vspline.h"
#include "../vgeometry/vsplinepath.h"
#include "../vmisc/exception/vexception.h"
#include "../vmisc/vabstractvalapplication.h"
#include "../vpatterndb/floatItemData/vgrainlinedata.h"
#include "../vpatterndb/floatItemData/vpatternlabeldata.h"
#include "../vpatterndb/floatItemData/vpiecelabeldata.h"
#include "../vpatterndb/vcontainer.h"
#include "../vpatterndb/vpiece.h"
#include "../vpatterndb/vpiecenode.h"
#include "../vpatterndb/vpiecepath.h"
#include "../vtools/tools/vinteractivetool.h"
#include "../xml/vpattern.h"
#include "vpatternedit.h"

namespace
{
//---------------------------------------------------------------------------------------------------------------------
auto Choice(const QString &key, const QString &label, const QStringList &options, int value = 0) -> VFunctionField
{
    return {key, label, VFieldType::Choice, value, options, false};
}

//---------------------------------------------------------------------------------------------------------------------
auto Plain(const QString &key, const QString &label, const QString &value) -> VFunctionField
{
    return {key, label, VFieldType::PlainFormula, value, {}, false};
}

//---------------------------------------------------------------------------------------------------------------------
void RequireDifferent(quint32 p1, quint32 p2)
{
    if (p1 == p2)
    {
        throw VException(VFunctionKeys::tr("Kies twee verschillende punten."));
    }
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Reads "x y" pairs. An empty line starts a new contour. */
auto ReadCoordinates(const QString &content) -> QVector<QVector<QPointF>>
{
    static const QRegularExpression newLine(QStringLiteral("\\r\\n|\\n|\\r"));
    static const QRegularExpression pair(QStringLiteral(
        "^\\s*(?:[^\\s;,\\d.+-][^;,\\s]*[;,\\s]+)?([-+]?\\d+(?:[.]\\d+)?)\\s*[;,\\s]\\s*([-+]?\\d+(?:[.]\\d+)?)"
        "\\s*$"));
    static const QRegularExpression decimalComma(QStringLiteral("(\\d),(\\d)"));

    QVector<QVector<QPointF>> contours{{}};
    const QStringList lines = content.split(newLine);
    for (QString line : lines)
    {
        if (line.trimmed().isEmpty())
        {
            if (!contours.constLast().isEmpty())
            {
                contours.append(QVector<QPointF>());
            }
            continue;
        }
        if (line.contains(QChar(';')) || line.contains(QChar('\t')))
        {
            line.replace(decimalComma, QStringLiteral("\\1.\\2"));
        }
        if (const QRegularExpressionMatch match = pair.match(line); match.hasMatch())
        {
            contours.last().append(QPointF(match.captured(1).toDouble(), match.captured(2).toDouble()));
        }
    }
    if (contours.constLast().isEmpty())
    {
        contours.removeLast();
    }
    return contours;
}
} // namespace

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreateF1()
{
    AddTab(tr("F1 Punten en lijnen"));
    AddForm(QStringLiteral("Add Point"),
            tr("Plaatst een los punt (type 1 of type 2) op een willekeurige plek of op een bestaande lijn."),
            [this]() { return AddPointSpec(); });
    AddForm(QStringLiteral("Relative Point"),
            tr("Maakt een punt op een exacte X- en Y-afstand ten opzichte van een geselecteerd referentiepunt."),
            [this]() { return RelativePointSpec(); });
    AddForm(QStringLiteral("Developed"),
            tr("Plaatst een punt langs een bestaande curve op een exacte afstand, gemeten over de curve."),
            [this]() { return DevelopedSpec(); });
    AddExisting(QStringLiteral("Intersection"),
                tr("Creëert een punt precies op het snijpunt van twee lijnen."),
                QStringLiteral("intersection"));
    AddForm(QStringLiteral("Division"),
            tr("Deelt een geselecteerde lijn of curve in gelijke stukken en plaatst daar tussenpunten."),
            [this]() { return DivisionSpec(); });
    AddExisting(QStringLiteral("Straight"),
                tr("Tekent een rechte lijn tussen twee punten."),
                QStringLiteral("straight"));
    AddExisting(QStringLiteral("Bezier"),
                tr("Tekent een vloeiende curve met aanpasbare buigpunten (handles)."),
                QStringLiteral("bezier"));
    AddForm(QStringLiteral("Parallel"),
            tr("Maakt een lijn of curve op een exacte parallelle afstand van een bestaande lijn."),
            [this]() { return ParallelSpec(); });
    AddForm(QStringLiteral("Perpendicular"),
            tr("Tekent een lijn exact haaks (90°) op een andere lijn."),
            [this]() { return PerpendicularSpec(); });
    AddForm(QStringLiteral("Duplicate"),
            tr("Kopieert geselecteerde lijnen, punten of vormen naar een andere plek in het werkgebied."),
            [this]() { return DuplicateSpec(); });
    AddForm(QStringLiteral("Digit"),
            tr("Leest een papieren patroon in. Kies een bestand met coördinaten van een digitizer, of een foto of scan "
               "om over te trekken."),
            [this]() { return DigitSpec(); });
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::AddPointSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr("Klik op een lege plek voor een los punt: X en Y worden dan ingevuld, gemeten vanaf het basispunt. "
                   "Of kies een curve of twee punten voor een punt op een lijn.");
    spec.clickSetsXY = true;
    spec.xyBase = QStringLiteral("base");
    VFunctionField base = PointField(QStringLiteral("base"), tr("Basispunt"));
    spec.fields = {Choice(QStringLiteral("type"),
                          tr("Type"),
                          {tr("Type 1 - eind- of hoekpunt"), tr("Type 2 - curvepunt (zonder label)")}),
                   Choice(QStringLiteral("where"),
                          tr("Plaats"),
                          {tr("Los punt (X en Y)"), tr("Op lijn tussen twee punten"), tr("Op curve")}),
                   base,
                   PointField(QStringLiteral("end"), tr("Eindpunt van de lijn"), true),
                   {QStringLiteral("curve"), tr("Curve"), VFieldType::Curve, {}, {}, true},
                   FormulaField(QStringLiteral("x"), tr("X (rechts +)"), QStringLiteral("5")),
                   FormulaField(QStringLiteral("y"), tr("Y (omhoog +)"), QStringLiteral("0")),
                   FormulaField(QStringLiteral("distance"), tr("Afstand vanaf het begin"), QStringLiteral("1"))};
    spec.apply = [this](const Values &values) -> QString
    {
        Edit(tr("punt toevoegen"),
             [this, &values](VPatternEdit &edit)
             {
                 edit.SetHelpers(values.Choice(QStringLiteral("type")) == 1);
                 switch (values.Choice(QStringLiteral("where")))
                 {
                     case 1:
                         RequireDifferent(values.Id(QStringLiteral("base")), values.Id(QStringLiteral("end")));
                         edit.AlongLine(values.Id(QStringLiteral("base")),
                                        values.Id(QStringLiteral("end")),
                                        values.Formula(QStringLiteral("distance")));
                         break;
                     case 2:
                         edit.CutCurve(values.Id(QStringLiteral("curve")), values.Formula(QStringLiteral("distance")));
                         break;
                     default:
                     {
                         const quint32 base = values.OptionalId(QStringLiteral("base"));
                         edit.Offset(base == NULL_ID ? edit.BasePoint() : base,
                                     values.Formula(QStringLiteral("x")),
                                     values.Formula(QStringLiteral("y")));
                         break;
                     }
                 }
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::RelativePointSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.clickSetsXY = true;
    spec.xyBase = QStringLiteral("base");
    spec.fields = {PointField(QStringLiteral("base"), tr("Referentiepunt")),
                   FormulaField(QStringLiteral("x"), tr("X (rechts +)"), QStringLiteral("5")),
                   FormulaField(QStringLiteral("y"), tr("Y (omhoog +)"), QStringLiteral("5"))};
    spec.apply = [this](const Values &values) -> QString
    {
        Edit(tr("relatief punt"),
             [&values](VPatternEdit &edit)
             {
                 edit.Offset(values.Id(QStringLiteral("base")),
                             values.Formula(QStringLiteral("x")),
                             values.Formula(QStringLiteral("y")));
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::DevelopedSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.fields = {{QStringLiteral("curve"), tr("Curve"), VFieldType::Curve, {}, {}, false},
                   FormulaField(QStringLiteral("distance"), tr("Afstand over de curve"), QStringLiteral("5")),
                   Choice(QStringLiteral("from"), tr("Gemeten vanaf"), {tr("het begin"), tr("het einde")})};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 curve = values.Id(QStringLiteral("curve"));
        const qreal length = ToUnit(m_host.data->GeometricObject<VAbstractCurve>(curve)->GetLength());
        if (const qreal distance = values.Number(QStringLiteral("distance")); distance < 0 || distance > length)
        {
            throw VException(
                tr("De afstand moet tussen 0 en de curvelengte (%1) liggen.").arg(QString::number(length, 'f', 2)));
        }
        Edit(tr("punt op curve"),
             [this, &values, curve](VPatternEdit &edit)
             {
                 const QString distance = values.Formula(QStringLiteral("distance"));
                 edit.CutCurve(curve,
                               values.Choice(QStringLiteral("from")) == 0
                                   ? distance
                                   : QStringLiteral("%1 - (%2)").arg(Name(curve), distance));
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::DivisionSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.fields = {PointField(QStringLiteral("p1"), tr("Beginpunt van de lijn"), true),
                   PointField(QStringLiteral("p2"), tr("Eindpunt van de lijn"), true),
                   {QStringLiteral("curve"), tr("Of een curve"), VFieldType::Curve, {}, {}, true},
                   Plain(QStringLiteral("count"), tr("Aantal stukken"), QStringLiteral("3"))};
    spec.apply = [this](const Values &values) -> QString
    {
        const int count = qRound(values.Number(QStringLiteral("count")));
        if (count < 2 || count > 100)
        {
            throw VException(tr("Het aantal stukken moet tussen 2 en 100 liggen."));
        }
        const quint32 curve = values.OptionalId(QStringLiteral("curve"));
        if (curve == NULL_ID)
        {
            RequireDifferent(values.Id(QStringLiteral("p1")), values.Id(QStringLiteral("p2")));
        }
        Edit(tr("lijn verdelen"),
             [this, &values, count, curve](VPatternEdit &edit)
             {
                 for (int i = 1; i < count; ++i)
                 {
                     const QString part = QStringLiteral("%1*%2/%3")
                                              .arg(curve == NULL_ID ? QStringLiteral("CurrentLength") : Name(curve))
                                              .arg(i)
                                              .arg(count);
                     curve == NULL_ID
                         ? edit.AlongLine(values.Id(QStringLiteral("p1")), values.Id(QStringLiteral("p2")), part)
                         : edit.CutCurve(curve, part);
                 }
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ParallelSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.fields = {PointField(QStringLiteral("p1"), tr("Beginpunt van de lijn"), true),
                   PointField(QStringLiteral("p2"), tr("Eindpunt van de lijn"), true),
                   {QStringLiteral("curve"), tr("Of een curve"), VFieldType::Curve, {}, {}, true},
                   FormulaField(QStringLiteral("distance"), tr("Afstand (min = andere kant)"), QStringLiteral("1"))};
    spec.apply = [this](const Values &values) -> QString
    {
        const QString distance = values.Formula(QStringLiteral("distance"));
        if (qFuzzyIsNull(values.Number(QStringLiteral("distance"))))
        {
            throw VException(tr("De afstand mag niet nul zijn."));
        }
        const quint32 curve = values.OptionalId(QStringLiteral("curve"));
        if (curve == NULL_ID)
        {
            RequireDifferent(values.Id(QStringLiteral("p1")), values.Id(QStringLiteral("p2")));
        }
        Edit(tr("parallelle lijn"),
             [&values, &distance, curve](VPatternEdit &edit)
             {
                 if (curve != NULL_ID)
                 {
                     edit.ParallelCurve(curve, distance);
                     return;
                 }
                 const quint32 p1 = values.Id(QStringLiteral("p1"));
                 const quint32 p2 = values.Id(QStringLiteral("p2"));
                 edit.Line(edit.Normal(p1, p2, distance, 0), edit.Normal(p2, p1, distance, 180));
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::PerpendicularSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr("Tekent een lijn exact haaks (90°) op de lijn tussen twee punten. Zonder lengte loopt de lijn tot "
                   "aan die lijn.");
    spec.fields = {PointField(QStringLiteral("p1"), tr("Lijn: eerste punt")),
                   PointField(QStringLiteral("p2"), tr("Lijn: tweede punt")),
                   PointField(QStringLiteral("base"), tr("Haakse lijn door punt")),
                   FormulaField(QStringLiteral("length"), tr("Lengte (min = andere kant)"), QString(), true)};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 p1 = values.Id(QStringLiteral("p1"));
        const quint32 p2 = values.Id(QStringLiteral("p2"));
        const quint32 base = values.Id(QStringLiteral("base"));
        RequireDifferent(p1, p2);
        const QString length = values.Formula(QStringLiteral("length"));
        if (length.isEmpty() && (base == p1 || base == p2))
        {
            throw VException(tr("Dit punt ligt op de lijn. Vul een lengte in."));
        }
        Edit(tr("haakse lijn"),
             [this, p1, p2, base, &length](VPatternEdit &edit)
             {
                 length.isEmpty()
                     ? edit.Height(base, p1, p2)
                     : edit.EndLine(base, length, AngleVariable(edit, p1, p2) + QStringLiteral(" + 90"), TypeLineLine);
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::DuplicateSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.fields = {ObjectsField(),
                   WholePieceField(),
                   FormulaField(QStringLiteral("x"), tr("Verplaatsing X (rechts +)"), QStringLiteral("10")),
                   FormulaField(QStringLiteral("y"), tr("Verplaatsing Y (omhoog +)"), QStringLiteral("0")),
                   {QStringLiteral("lines"),
                    tr("Rechte lijnen tussen de punten meekopiëren"),
                    VFieldType::Check,
                    true,
                    {},
                    false}};
    spec.apply = [this](const Values &values) -> QString
    {
        Edit(tr("dupliceren"),
             [this, &values](VPatternEdit &edit)
             {
                 const QVector<quint32> objects = Selection(edit, values);
                 const QString x = values.Formula(QStringLiteral("x"));
                 const QString y = values.Formula(QStringLiteral("y"));
                 const QHash<quint32, quint32> ids = edit.Operation(QStringLiteral("moving"),
                                                                    objects,
                                                                    {{AttrLength, VPatternEdit::OffsetLength(x, y)},
                                                                     {AttrAngle, VPatternEdit::OffsetAngle(x, y)},
                                                                     {AttrRotationAngle, QStringLiteral("0")},
                                                                     {AttrCenter, QStringLiteral("0")}});
                 if (values.Check(QStringLiteral("lines")))
                 {
                     CopyLines(edit, ids);
                 }
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Draws the visible lines between the sources of an operation again between the results. */
void VFunctionKeys::CopyLines(VPatternEdit &edit, const QHash<quint32, quint32> &ids) const
{
    QVector<QPair<quint32, quint32>> lines;
    QDomElement element = edit.Calculation().firstChildElement();
    while (!element.isNull())
    {
        const bool visible = element.attribute(AttrTypeLine, TypeLineNone) != TypeLineNone;
        const bool line = element.tagName() == VDomDocument::TagLine;
        if (visible && (line || element.tagName() == VAbstractPattern::TagPoint))
        {
            const quint32 first
                = element.attribute(element.hasAttribute(AttrBasePoint) ? AttrBasePoint : AttrFirstPoint).toUInt();
            const quint32 second = element.attribute(line ? AttrSecondPoint : VDomDocument::AttrId).toUInt();
            if (ids.contains(first) && ids.contains(second))
            {
                lines.append({ids.value(first), ids.value(second)});
            }
        }
        element = element.nextSiblingElement();
    }
    for (const auto &line : std::as_const(lines))
    {
        edit.Line(line.first, line.second);
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::DigitSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr("Coördinaten: een tekst- of CSV-bestand met op elke regel X en Y, een lege regel begint een nieuwe "
                   "contour. Foto of scan: kies een afbeelding, stel daarna de schaal in bij de afbeelding en trek het "
                   "patroon over met Add Point.");
    spec.fields = {Choice(QStringLiteral("source"), tr("Bron"), {tr("Coördinatenbestand"), tr("Foto of scan")}),
                   {QStringLiteral("file"),
                    tr("Bestand"),
                    VFieldType::File,
                    {},
                    {tr("Coördinaten (*.txt *.csv *.xy *.dat)"), tr("Alle bestanden (*)")},
                    true},
                   Choice(QStringLiteral("unit"), tr("Eenheid in het bestand"), {tr("mm"), tr("cm"), tr("inch")}),
                   Choice(QStringLiteral("yaxis"), tr("Y-as"), {tr("omhoog"), tr("omlaag")}),
                   {QStringLiteral("closed"), tr("Contouren sluiten"), VFieldType::Check, true, {}, false}};
    spec.apply = [this](const Values &values) -> QString
    {
        if (values.Choice(QStringLiteral("source")) == 1)
        {
            m_host.actions.value(QStringLiteral("background"))->trigger();
            return tr("Stel de juiste schaal in bij de afbeelding. Trek het patroon daarna over met Add Point.");
        }

        QFile file(values.Text(QStringLiteral("file")));
        if (!file.open(QIODevice::ReadOnly))
        {
            throw VException(tr("Het bestand kan niet geopend worden: %1").arg(file.errorString()));
        }
        const QVector<QVector<QPointF>> contours = ReadCoordinates(QString::fromUtf8(file.readAll()));
        int count = 0;
        for (const QVector<QPointF> &contour : contours)
        {
            count += static_cast<int>(contour.size());
        }
        if (count < 2)
        {
            throw VException(tr("In het bestand staan geen regels met een X- en een Y-waarde."));
        }
        if (count > 2000)
        {
            throw VException(tr("Het bestand heeft %1 punten. Het maximum is 2000.").arg(count));
        }

        const Unit units[] = {Unit::Mm, Unit::Cm, Unit::Inch}; // NOLINT
        const Unit unit = units[values.Choice(QStringLiteral("unit"))];
        const int direction = values.Choice(QStringLiteral("yaxis")) == 0 ? 1 : -1;
        Edit(tr("coördinaten inlezen"),
             [this, &contours, &values, unit, direction](VPatternEdit &edit)
             {
                 const quint32 base = edit.BasePoint();
                 for (const QVector<QPointF> &contour : contours)
                 {
                     QVector<quint32> points;
                     for (const QPointF &point : contour)
                     {
                         points.append(
                             edit.Offset(base,
                                         QString::number(ToUnit(ToPixel(point.x(), unit)), 'f', 4),
                                         QString::number(ToUnit(ToPixel(point.y() * direction, unit)), 'f', 4)));
                     }
                     for (int i = 1; i < points.size(); ++i)
                     {
                         edit.Line(points.at(i - 1), points.at(i));
                     }
                     if (values.Check(QStringLiteral("closed")) && points.size() > 2
                         && contour.constFirst() != contour.constLast())
                     {
                         edit.Line(points.constLast(), points.constFirst());
                     }
                 }
             });
        return tr("%1 punten ingelezen in %2 contour(en).").arg(count).arg(contours.size());
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreateF2()
{
    AddTab(tr("F2 Knipjes en vormen"));
    AddForm(QStringLiteral("Notch"),
            tr("Plaatst een inknipmarkering (knipje) op een contourlijn van het patroondeel."),
            [this]() { return NotchSpec(); });
    AddForm(QStringLiteral("Orientation"),
            tr("Past de hoek van een knipje aan, bijvoorbeeld haaks op de lijn of volgens de draadrichting."),
            [this]() { return NotchOrientationSpec(); });
    AddForm(QStringLiteral("Rectangle"),
            tr("Tekent een rechthoek op basis van lengte en breedte."),
            [this]() { return RectangleSpec(); });
    AddForm(QStringLiteral("Circle / Arc"),
            tr("Tekent een cirkel of boog met behulp van een middelpunt en een straal."),
            [this]() { return CircleSpec(); });
    AddForm(QStringLiteral("Rotation"),
            tr("Draait een patroondeel of een selectie rond een gekozen draaipunt."),
            [this]() { return RotationSpec(false); });
    AddForm(QStringLiteral("2 Pts Rotation"),
            tr("Draait een patroondeel of een selectie zo dat een punt in de richting van een ander punt komt."),
            [this]() { return RotationSpec(true); });
    AddForm(QStringLiteral("Symmetry X/Y"),
            tr("Spiegelt het patroondeel horizontaal (X) of verticaal (Y)."),
            [this]() { return SymmetrySpec(); });
    AddForm(QStringLiteral("Axis"),
            tr("Definieert een as waarlangs wordt gespiegeld of gedraaid."),
            [this]() { return AxisSpec(); });
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::NotchSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr(
        "Plaatst een knipje op een punt van de contour, of op een afstand vanaf dat punt over de contourlijn.");
    spec.fields = {PieceField(),
                   NodeField(QStringLiteral("node"), tr("Punt op de contour")),
                   FormulaField(QStringLiteral("distance"), tr("Afstand vanaf het punt"), QStringLiteral("0")),
                   Choice(QStringLiteral("side"), tr("Richting"), {tr("met de klok mee"), tr("tegen de klok in")}),
                   Choice(QStringLiteral("shape"),
                          tr("Vorm"),
                          {tr("Streepje"),
                           tr("Twee streepjes"),
                           tr("Drie streepjes"),
                           tr("T"),
                           tr("V naar buiten"),
                           tr("V naar binnen"),
                           tr("U"),
                           tr("Blokje"),
                           tr("Vinkje")}),
                   FormulaField(QStringLiteral("length"), tr("Diepte van het knipje"), QString(), true)};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 piece = values.Id(QStringLiteral("piece"));
        const quint32 nodeId = values.Id(QStringLiteral("node"));
        const auto line = static_cast<PassmarkLineType>(values.Choice(QStringLiteral("shape")));
        const QString length = values.Formula(QStringLiteral("length"));

        if (const qreal distance = values.Number(QStringLiteral("distance")); qFuzzyIsNull(distance))
        {
            EditPiece(piece,
                      tr("knipje"),
                      [nodeId, line, &length](VPiece &newPiece)
                      {
                          const int index = newPiece.GetPath().indexOfNode(nodeId);
                          VPieceNode node = newPiece.GetPath().at(index);
                          node.SetPassmark(true);
                          node.SetPassmarkLineType(line);
                          node.SetManualPassmarkLength(!length.isEmpty());
                          if (!length.isEmpty())
                          {
                              node.SetFormulaPassmarkLength(length);
                          }
                          newPiece.GetPath()[index] = node;
                      });
            return {};
        }

        Edit(tr("knipje"),
             [this, &values, piece, nodeId, line, &length](VPatternEdit &edit)
             {
                 edit.SetHelpers(true);
                 VContourEdit contour(edit, m_host.doc, m_host.data, piece);
                 const int index = contour.IndexOf(nodeId);
                 const bool forward = values.Choice(QStringLiteral("side")) == 0;
                 VContourItem notch = VContourEdit::NewPoint(
                     contour.EdgePoint(index,
                                       forward,
                                       values.Formula(QStringLiteral("distance")),
                                       values.Number(QStringLiteral("distance"))));
                 notch.node = m_host.doc->createElement(VAbstractPattern::TagNode);
                 notch.node.setAttribute(AttrType, QStringLiteral("NodePoint"));
                 notch.node.setAttribute(VAbstractPattern::AttrNodePassmark, trueStr);
                 notch.node.setAttribute(VAbstractPattern::AttrNodePassmarkLine, PassmarkLineTypeToString(line));
                 notch.node.setAttribute(VAbstractPattern::AttrNodePassmarkAngle, QStringLiteral("straightforward"));
                 if (!length.isEmpty())
                 {
                     notch.node.setAttribute(VAbstractPattern::AttrManualPassmarkLength, trueStr);
                     notch.node.setAttribute(VAbstractPattern::AttrPassmarkLength, length);
                 }
                 contour.ReplaceContour(contour.Inserted(index, forward, {notch}));
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::NotchOrientationSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.fields = {PieceField(),
                   NodeField(QStringLiteral("node"), tr("Punt met knipje")),
                   Choice(QStringLiteral("way"),
                          tr("Richting"),
                          {tr("Haaks op de lijn"),
                           tr("Bissectrice"),
                           tr("Verlengde van beide lijnen"),
                           tr("Verlengde van de vorige lijn"),
                           tr("Verlengde van de volgende lijn"),
                           tr("Volgens de draadrichting"),
                           tr("Vaste hoek")}),
                   FormulaField(QStringLiteral("angle"),
                                tr("Hoek bij vaste hoek (0 = rechts, tegen de klok in)"),
                                QStringLiteral("90"))};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 piece = values.Id(QStringLiteral("piece"));
        const quint32 nodeId = values.Id(QStringLiteral("node"));
        if (!m_host.data->GetPiece(piece)
                 .GetPath()
                 .at(m_host.data->GetPiece(piece).GetPath().indexOfNode(nodeId))
                 .IsPassmark())
        {
            throw VException(tr("Dit punt heeft geen knipje. Plaats het eerst met Notch."));
        }
        EditPiece(piece,
                  tr("richting van knipje"),
                  [&values, nodeId](VPiece &newPiece)
                  {
                      const int index = newPiece.GetPath().indexOfNode(nodeId);
                      VPieceNode node = newPiece.GetPath().at(index);
                      const int way = values.Choice(QStringLiteral("way"));
                      const PassmarkAngleType types[] = {PassmarkAngleType::Straightforward,
                                                         PassmarkAngleType::Bisector,
                                                         PassmarkAngleType::Intersection,
                                                         PassmarkAngleType::IntersectionOnlyLeft,
                                                         PassmarkAngleType::IntersectionOnlyRight,
                                                         PassmarkAngleType::Straightforward,
                                                         PassmarkAngleType::Straightforward}; // NOLINT
                      node.SetPassmarkAngleType(types[way]);
                      node.SetManualPassmarkAngle(way >= 5);
                      if (way == 5)
                      {
                          node.SetFormulaPassmarkAngle(newPiece.GetGrainlineGeometry().GetRotation());
                      }
                      else if (way == 6)
                      {
                          node.SetFormulaPassmarkAngle(values.Formula(QStringLiteral("angle")));
                      }
                      newPiece.GetPath()[index] = node;
                  });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::RectangleSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.fields = {PointField(QStringLiteral("base"), tr("Hoekpunt linksonder")),
                   FormulaField(QStringLiteral("length"), tr("Lengte (omhoog)"), QStringLiteral("20")),
                   FormulaField(QStringLiteral("width"), tr("Breedte (naar rechts)"), QStringLiteral("10"))};
    spec.apply = [this](const Values &values) -> QString
    {
        if (qFuzzyIsNull(values.Number(QStringLiteral("length")))
            || qFuzzyIsNull(values.Number(QStringLiteral("width"))))
        {
            throw VException(tr("Lengte en breedte mogen niet nul zijn."));
        }
        Edit(tr("rechthoek"),
             [&values](VPatternEdit &edit)
             {
                 const quint32 base = values.Id(QStringLiteral("base"));
                 const QString length = values.Formula(QStringLiteral("length"));
                 const QString width = values.Formula(QStringLiteral("width"));
                 const quint32 p2 = edit.EndLine(base, length, QStringLiteral("90"), TypeLineLine);
                 const quint32 p3 = edit.EndLine(p2, width, QStringLiteral("0"), TypeLineLine);
                 const quint32 p4 = edit.EndLine(base, width, QStringLiteral("0"), TypeLineLine);
                 edit.Line(p3, p4);
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::CircleSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr("Tekent een boog rond een middelpunt. Van 0 tot 360 graden is het een hele cirkel.");
    spec.fields = {PointField(QStringLiteral("center"), tr("Middelpunt")),
                   FormulaField(QStringLiteral("radius"), tr("Straal"), QStringLiteral("5")),
                   FormulaField(QStringLiteral("angle1"), tr("Beginhoek"), QStringLiteral("0")),
                   FormulaField(QStringLiteral("angle2"), tr("Eindhoek"), QStringLiteral("360"))};
    spec.apply = [this](const Values &values) -> QString
    {
        if (values.Number(QStringLiteral("radius")) <= 0)
        {
            throw VException(tr("De straal moet groter dan nul zijn."));
        }
        if (qFuzzyCompare(values.Number(QStringLiteral("angle1")) + 1000,
                          values.Number(QStringLiteral("angle2")) + 1000))
        {
            throw VException(tr("De begin- en eindhoek mogen niet gelijk zijn."));
        }
        Edit(tr("cirkel of boog"),
             [&values](VPatternEdit &edit)
             {
                 edit.Arc(values.Id(QStringLiteral("center")),
                          values.Formula(QStringLiteral("radius")),
                          values.Formula(QStringLiteral("angle1")),
                          values.Formula(QStringLiteral("angle2")));
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::RotationSpec(bool twoPoints) -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = twoPoints ? tr("Draait een kopie van de selectie rond het draaipunt. De lijn van het draaipunt naar "
                               "punt 1 komt in de richting van punt 2.")
                          : tr("Draait een kopie van de selectie rond het draaipunt. Het origineel blijft staan, want "
                               "andere delen kunnen ervan afhangen.");
    spec.fields = {ObjectsField(), WholePieceField(), PointField(QStringLiteral("center"), tr("Draaipunt"))};
    if (twoPoints)
    {
        spec.fields.append(PointField(QStringLiteral("p1"), tr("Punt 1 (van)")));
        spec.fields.append(PointField(QStringLiteral("p2"), tr("Punt 2 (naar)")));
    }
    else
    {
        spec.fields.append(FormulaField(QStringLiteral("angle"), tr("Hoek (tegen de klok in)"), QStringLiteral("90")));
    }
    spec.apply = [this, twoPoints](const Values &values) -> QString
    {
        const quint32 center = values.Id(QStringLiteral("center"));
        if (twoPoints)
        {
            RequireDifferent(center, values.Id(QStringLiteral("p1")));
            RequireDifferent(center, values.Id(QStringLiteral("p2")));
        }
        Edit(tr("draaien"),
             [this, &values, twoPoints, center](VPatternEdit &edit)
             {
                 const QVector<quint32> objects = Selection(edit, values);
                 const QString angle = twoPoints
                                           ? QStringLiteral("%1 - %2")
                                                 .arg(AngleVariable(edit, center, values.Id(QStringLiteral("p2"))),
                                                      AngleVariable(edit, center, values.Id(QStringLiteral("p1"))))
                                           : values.Formula(QStringLiteral("angle"));
                 CopyLines(edit,
                           edit.Operation(QStringLiteral("rotation"),
                                          objects,
                                          {{AttrCenter, QString::number(center)}, {AttrAngle, angle}}));
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::SymmetrySpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.fields = {ObjectsField(),
                   WholePieceField(),
                   PointField(QStringLiteral("center"), tr("As loopt door punt")),
                   Choice(QStringLiteral("way"),
                          tr("Spiegelen"),
                          {tr("X - horizontaal (links en rechts wisselen)"),
                           tr("Y - verticaal (boven en onder wisselen)")})};
    spec.apply = [this](const Values &values) -> QString
    {
        Edit(tr("spiegelen"),
             [this, &values](VPatternEdit &edit)
             {
                 CopyLines(edit,
                           edit.Operation(QStringLiteral("flippingByAxis"),
                                          Selection(edit, values),
                                          {{AttrCenter, QString::number(values.Id(QStringLiteral("center")))},
                                           {AttrAxisType,
                                            values.Choice(QStringLiteral("way")) == 0 ? QStringLiteral("1")
                                                                                      : QStringLiteral("2")}}));
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::AxisSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr(
        "Tekent een as door twee punten, of door één punt onder een hoek. Kies punten of curves om ze meteen "
        "langs deze as te spiegelen.");
    spec.fields = {PointField(QStringLiteral("p1"), tr("Eerste punt")),
                   PointField(QStringLiteral("p2"), tr("Tweede punt"), true),
                   FormulaField(QStringLiteral("angle"), tr("Hoek als er geen tweede punt is"), QStringLiteral("90")),
                   FormulaField(QStringLiteral("length"), tr("Lengte als er geen tweede punt is"), QStringLiteral("30")),
                   {QStringLiteral("objects"), tr("Spiegelen"), VFieldType::Objects, {}, {}, true},
                   WholePieceField()};
    spec.apply = [this](const Values &values) -> QString
    {
        Edit(tr("as"),
             [this, &values](VPatternEdit &edit)
             {
                 const quint32 p1 = values.Id(QStringLiteral("p1"));
                 quint32 p2 = values.OptionalId(QStringLiteral("p2"));
                 RequireDifferent(p1, p2);
                 if (p2 == NULL_ID)
                 {
                     p2 = edit.EndLine(p1,
                                       values.Formula(QStringLiteral("length")),
                                       values.Formula(QStringLiteral("angle")),
                                       TypeLineDashDotLine);
                 }
                 else
                 {
                     edit.Line(p1, p2, TypeLineDashDotLine);
                 }
                 if (!values.Ids(QStringLiteral("objects")).isEmpty()
                     || values.OptionalId(QStringLiteral("wholePiece")) != NULL_ID)
                 {
                     QVector<quint32> objects = Selection(edit, values);
                     objects.removeAll(p1);
                     objects.removeAll(p2);
                     CopyLines(edit,
                               edit.Operation(QStringLiteral("flippingByLine"),
                                              objects,
                                              {{AttrP1Line, QString::number(p1)}, {AttrP2Line, QString::number(p2)}}));
                 }
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreateF3()
{
    AddTab(tr("F3 Bewerken"));
    AddForm(QStringLiteral("Move"),
            tr("Verplaatst een punt of lijn vrij of met exacte coördinaten."),
            [this]() { return MoveSpec(); });
    AddForm(QStringLiteral("Reshape"),
            tr("Vervormt een curve zonder de eindpunten te verplaatsen."),
            [this]() { return ReshapeSpec(); });
    AddForm(QStringLiteral("Pin / Unpin"),
            tr("Zet punten tijdelijk vast, zodat ze niet verschuiven tijdens vervorming of uitrekken."),
            [this]() { return PinSpec(); });
    AddForm(QStringLiteral("Stretch"),
            tr("Rekt een lijn of deel uit, of krimpt het in, tussen twee punten."),
            [this]() { return StretchSpec(); });
    AddForm(QStringLiteral("Merge"),
            tr("Voegt twee op elkaar aansluitende lijnstukken samen tot één doorlopende lijn."),
            [this]() { return MergeSpec(); });
    AddForm(QStringLiteral("Section / Cut"),
            tr("Splitst een lijn op een geselecteerd punt in twee aparte segmenten."),
            [this]() { return SectionSpec(); });
    AddForm(QStringLiteral("Adjust 2 Lines"),
            tr("Verlengt of verkort twee lijnen zodat ze exact in een hoekpunt snijden."),
            [this]() { return AdjustSpec(); });
    AddForm(QStringLiteral("Deletion"),
            tr("Verwijdert punten, lijnen, knipjes of tekst."),
            [this]() { return DeletionSpec(); });
    AddForm(QStringLiteral("Add / Remove Handle"),
            tr("Voegt een Bézier-buigpunt toe, of verwijdert het om een lijn recht te maken."),
            [this]() { return HandleSpec(); });
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::MoveSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr(
        "Kies de punten en vul de verplaatsing of de nieuwe plaats in. Klik op een lege plek om die plaats te "
        "gebruiken. Punten die van het verplaatste punt afhangen, schuiven mee. Zet ze vast met Pin als dat "
        "niet mag.");
    spec.clickSetsXY = true;
    spec.xyBase = QStringLiteral("origin");
    spec.fields = {ObjectsField(),
                   Choice(QStringLiteral("way"),
                          tr("X en Y zijn"),
                          {tr("de verplaatsing"), tr("de plaats, gemeten vanaf het nulpunt")}),
                   PointField(QStringLiteral("origin"), tr("Nulpunt"), true),
                   Plain(QStringLiteral("x"), tr("X (rechts +)"), QStringLiteral("0")),
                   Plain(QStringLiteral("y"), tr("Y (omhoog +)"), QStringLiteral("0"))};
    spec.apply = [this](const Values &values) -> QString
    {
        const auto *app = VAbstractValApplication::VApp();
        Edit(tr("verplaatsen"),
             [this, &values, app](VPatternEdit &edit)
             {
                 const QVector<quint32> points = PointsOf(edit, Selection(edit, values));
                 QHash<quint32, QPointF> pinned = PinnedPositions();
                 for (const quint32 id : points)
                 {
                     pinned.remove(id);
                 }

                 const QPointF offset(app->toPixel(values.Number(QStringLiteral("x"))),
                                      -app->toPixel(values.Number(QStringLiteral("y"))));
                 QHash<quint32, QPointF> targets;
                 if (values.Choice(QStringLiteral("way")) == 1)
                 {
                     const quint32 origin = values.OptionalId(QStringLiteral("origin"));
                     const QPointF place = Position(origin == NULL_ID ? edit.BasePoint() : origin) + offset;
                     const QPointF difference = place - Position(points.constFirst());
                     for (const quint32 id : points)
                     {
                         targets.insert(id, Position(id) + difference);
                     }
                 }
                 else if (points.size() == 1)
                 {
                     // Keep the formula of the user in the pattern.
                     edit.Shift(points.constFirst(),
                                values.Formula(QStringLiteral("x")),
                                values.Formula(QStringLiteral("y")));
                     Parse();
                 }
                 else
                 {
                     for (const quint32 id : points)
                     {
                         targets.insert(id, Position(id) + offset);
                     }
                 }
                 for (auto i = pinned.cbegin(); i != pinned.cend(); ++i)
                 {
                     targets.insert(i.key(), i.value());
                 }
                 PlacePoints(edit, targets);
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Formulas of the nodes of a curve that the user has drawn with handles. Empty for other curves. */
auto VFunctionKeys::CurveNodes(VPatternEdit &edit, quint32 curve) const -> QVector<VSplineNode>
{
    const QDomElement element = edit.Find(curve);
    const QString type = element.attribute(AttrType);
    const QString name = m_host.data->GetGObject(curve)->name();
    const auto Part = [&name](const QString &head, int segment) -> QString
    { return segment == 0 ? head + name : QStringLiteral("%1%2_Seg_%3").arg(head, name).arg(segment); };

    QVector<quint32> points;
    bool path = false;
    if (type == QLatin1String("simpleInteractive") || type == QLatin1String("cubicBezier"))
    {
        points = {element.attribute(AttrPoint1).toUInt(), element.attribute(AttrPoint4).toUInt()};
    }
    else if (type == QLatin1String("pathInteractive"))
    {
        path = true;
        QDomElement point = element.firstChildElement(TagPathPoint);
        while (!point.isNull())
        {
            points.append(point.attribute(AttrPSpline).toUInt());
            point = point.nextSiblingElement(TagPathPoint);
        }
    }

    QVector<VSplineNode> nodes;
    for (int i = 0; i < points.size(); ++i)
    {
        VSplineNode node;
        node.point = points.at(i);
        if (i > 0)
        {
            const int segment = path ? i : 0;
            node.angle1 = Part(QStringLiteral("Angle2"), segment);
            node.length1 = Part(QStringLiteral("C2Length"), segment);
        }
        if (i + 1 < points.size())
        {
            const int segment = path ? i + 1 : 0;
            node.angle2 = Part(QStringLiteral("Angle1"), segment);
            node.length2 = Part(QStringLiteral("C1Length"), segment);
        }
        nodes.append(node);
    }
    if (nodes.size() > 1)
    {
        nodes.first().angle1 = QStringLiteral("%1 + 180").arg(nodes.constFirst().angle2);
        nodes.last().angle2 = QStringLiteral("%1 + 180").arg(nodes.constLast().angle1);
    }
    return nodes;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ReshapeSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr("Trekt het midden van een curve over de ingevulde afstand. De eindpunten blijven staan. De formules "
                   "van de buigpunten van dit curvedeel worden vervangen door getallen.");
    spec.fields = {{QStringLiteral("curve"), tr("Curve"), VFieldType::Curve, {}, {}, false},
                   Plain(QStringLiteral("segment"), tr("Curvedeel (1 = eerste)"), QStringLiteral("1")),
                   Plain(QStringLiteral("x"), tr("X (rechts +)"), QStringLiteral("0")),
                   Plain(QStringLiteral("y"), tr("Y (omhoog +)"), QStringLiteral("0.5"))};
    spec.apply = [this](const Values &values) -> QString
    {
        const auto *app = VAbstractValApplication::VApp();
        const quint32 curve = values.Id(QStringLiteral("curve"));
        // The middle of a cubic curve moves 3/4 of the distance of its two control points.
        const QPointF shift = QPointF(app->toPixel(values.Number(QStringLiteral("x"))),
                                      -app->toPixel(values.Number(QStringLiteral("y"))))
                              * 4.0 / 3.0;
        Edit(tr("curve vervormen"),
             [this, &values, curve, shift](VPatternEdit &edit)
             {
                 QDomElement element = edit.Find(curve);
                 const QString type = element.attribute(AttrType);
                 const auto Set = [this](QDomElement &target,
                                         const QString &angle,
                                         const QString &length,
                                         const QPointF &from,
                                         const QPointF &to)
                 {
                     const QLineF handle(from, to);
                     target.setAttribute(angle, QString::number(handle.angle(), 'f', 6));
                     target.setAttribute(length, QString::number(ToUnit(handle.length()), 'f', 6));
                 };

                 if (type == QLatin1String("simpleInteractive"))
                 {
                     const auto spline = m_host.data->GeometricObject<VSpline>(curve);
                     Set(element,
                         AttrAngle1,
                         AttrLength1,
                         static_cast<QPointF>(spline->GetP1()),
                         static_cast<QPointF>(spline->GetP2()) + shift);
                     Set(element,
                         AttrAngle2,
                         AttrLength2,
                         static_cast<QPointF>(spline->GetP4()),
                         static_cast<QPointF>(spline->GetP3()) + shift);
                     return;
                 }
                 if (type != QLatin1String("pathInteractive"))
                 {
                     throw VException(tr("Alleen een curve met buigpunten is te vervormen. Dit object is %1.")
                                          .arg(m_host.data->GetGObject(curve)->ObjectName()));
                 }

                 const auto path = m_host.data->GeometricObject<VSplinePath>(curve);
                 const int segment = qRound(values.Number(QStringLiteral("segment")));
                 if (segment < 1 || segment > path->CountSubSpl())
                 {
                     throw VException(tr("Deze curve heeft %1 delen.").arg(path->CountSubSpl()));
                 }
                 const VSpline spline = path->GetSpline(segment);
                 QDomElement first = element.firstChildElement(TagPathPoint);
                 for (int i = 1; i < segment; ++i)
                 {
                     first = first.nextSiblingElement(TagPathPoint);
                 }
                 QDomElement second = first.nextSiblingElement(TagPathPoint);
                 const auto Opposite = [](const QString &angle) -> QString
                 { return QString::number(std::fmod(angle.toDouble() + 180, 360), 'f', 6); };
                 Set(first,
                     AttrAngle2,
                     AttrLength2,
                     static_cast<QPointF>(spline.GetP1()),
                     static_cast<QPointF>(spline.GetP2()) + shift);
                 first.setAttribute(AttrAngle1, Opposite(first.attribute(AttrAngle2)));
                 Set(second,
                     AttrAngle1,
                     AttrLength1,
                     static_cast<QPointF>(spline.GetP4()),
                     static_cast<QPointF>(spline.GetP3()) + shift);
                 second.setAttribute(AttrAngle2, Opposite(second.attribute(AttrAngle1)));
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::PinSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr("Vastgezette punten blijven staan bij Move en Stretch, ook als ze van een verplaatst punt afhangen. "
                   "Het vastzetten geldt tot u het patroon sluit.");
    spec.fields = {ObjectsField(),
                   Choice(QStringLiteral("way"), tr("Actie"), {tr("Vastzetten"), tr("Losmaken"), tr("Alles losmaken")})};
    spec.apply = [this](const Values &values) -> QString
    {
        const int way = values.Choice(QStringLiteral("way"));
        if (way == 2)
        {
            m_pins.clear();
        }
        else
        {
            VPatternEdit edit(m_host.doc, m_host.data);
            const QVector<quint32> points = PointsOf(edit, Selection(edit, values));
            for (const quint32 id : points)
            {
                way == 0 ? static_cast<void>(m_pins.insert(id)) : static_cast<void>(m_pins.remove(id));
            }
        }
        QStringList names;
        for (const quint32 id : std::as_const(m_pins))
        {
            names.append(Name(id));
        }
        names.sort();
        return names.isEmpty() ? tr("Er zijn geen vastgezette punten.") : tr("Vastgezet: %1").arg(names.join(", "));
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::StretchSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr(
        "Het vaste punt blijft staan, het trekpunt schuift over X en Y. De gekozen punten daartussen schuiven "
        "naar verhouding mee. Punten die met Pin vastgezet zijn, blijven staan.");
    spec.fields = {PointField(QStringLiteral("fixed"), tr("Vast punt")),
                   PointField(QStringLiteral("moving"), tr("Trekpunt")),
                   {QStringLiteral("objects"), tr("Meerekken"), VFieldType::Objects, {}, {}, true},
                   WholePieceField(),
                   Plain(QStringLiteral("x"), tr("X (rechts +)"), QStringLiteral("0")),
                   Plain(QStringLiteral("y"), tr("Y (omhoog +)"), QStringLiteral("0"))};
    spec.apply = [this](const Values &values) -> QString
    {
        const auto *app = VAbstractValApplication::VApp();
        const quint32 fixed = values.Id(QStringLiteral("fixed"));
        const quint32 moving = values.Id(QStringLiteral("moving"));
        RequireDifferent(fixed, moving);
        const QPointF shift(app->toPixel(values.Number(QStringLiteral("x"))),
                            -app->toPixel(values.Number(QStringLiteral("y"))));
        Edit(tr("uitrekken"),
             [this, &values, fixed, moving, shift](VPatternEdit &edit)
             {
                 QVector<quint32> points{moving};
                 if (!values.Ids(QStringLiteral("objects")).isEmpty()
                     || values.OptionalId(QStringLiteral("wholePiece")) != NULL_ID)
                 {
                     points += PointsOf(edit, Selection(edit, values));
                 }
                 const QPointF origin = Position(fixed);
                 const QPointF axis = Position(moving) - origin;
                 const qreal square = QPointF::dotProduct(axis, axis);
                 if (qFuzzyIsNull(square))
                 {
                     throw VException(tr("De twee punten liggen op dezelfde plaats."));
                 }
                 QHash<quint32, QPointF> targets;
                 for (const quint32 id : std::as_const(points))
                 {
                     const QPointF position = Position(id);
                     const qreal part = qBound(0.0, QPointF::dotProduct(position - origin, axis) / square, 1.0);
                     targets.insert(id, position + shift * part);
                 }
                 const QHash<quint32, QPointF> pinned = PinnedPositions();
                 for (auto i = pinned.cbegin(); i != pinned.cend(); ++i)
                 {
                     targets.insert(i.key(), i.value());
                 }
                 targets.insert(fixed, origin);
                 PlacePoints(edit, targets);
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::MergeSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr(
        "Kies twee curves die op elkaar aansluiten, of drie punten van twee rechte lijnen (A - B en B - C). De "
        "oude lijnen blijven verborgen bewaard, omdat formules ze kunnen gebruiken.");
    spec.fields = {{QStringLiteral("curve1"), tr("Eerste curve"), VFieldType::Curve, {}, {}, true},
                   {QStringLiteral("curve2"), tr("Tweede curve"), VFieldType::Curve, {}, {}, true},
                   PointField(QStringLiteral("a"), tr("Of lijnen: punt A"), true),
                   PointField(QStringLiteral("b"), tr("punt B (midden)"), true),
                   PointField(QStringLiteral("c"), tr("punt C"), true)};
    spec.apply = [this](const Values &values) -> QString
    {
        QString result;
        Edit(tr("lijnen samenvoegen"),
             [this, &values, &result](VPatternEdit &edit)
             {
                 if (values.OptionalId(QStringLiteral("curve1")) == NULL_ID)
                 {
                     const quint32 a = values.Id(QStringLiteral("a"));
                     const quint32 b = values.Id(QStringLiteral("b"));
                     const quint32 c = values.Id(QStringLiteral("c"));
                     RequireDifferent(a, c);
                     edit.RemoveLine(a, b);
                     edit.RemoveLine(b, c);
                     edit.Line(a, c);
                     const QLineF line(Position(a), Position(c));
                     QPointF foot;
                     const QPointF middle = Position(b);
                     if (line.intersects(QLineF(middle, middle + line.normalVector().p2() - line.p1()), &foot)
                             != QLineF::NoIntersection
                         && ToUnit(QLineF(middle, foot).length()) > 0.05)
                     {
                         result = tr("Let op: punt B ligt %1 naast de nieuwe rechte lijn.")
                                      .arg(ToUnit(QLineF(middle, foot).length()), 0, 'f', 2);
                     }
                     return;
                 }

                 const quint32 curve1 = values.Id(QStringLiteral("curve1"));
                 const quint32 curve2 = values.Id(QStringLiteral("curve2"));
                 RequireDifferent(curve1, curve2);
                 QVector<VSplineNode> first = CurveNodes(edit, curve1);
                 QVector<VSplineNode> second = CurveNodes(edit, curve2);
                 if (first.size() < 2 || second.size() < 2)
                 {
                     throw VException(tr("Alleen curves met buigpunten zijn samen te voegen, geen bogen of afgeleide "
                                         "curves."));
                 }
                 const auto Reverse = [](QVector<VSplineNode> &nodes)
                 {
                     std::reverse(nodes.begin(), nodes.end());
                     for (VSplineNode &node : nodes)
                     {
                         std::swap(node.angle1, node.angle2);
                         std::swap(node.length1, node.length2);
                     }
                 };
                 if (first.constLast().point != second.constFirst().point
                     && first.constLast().point != second.constLast().point)
                 {
                     Reverse(first);
                 }
                 if (first.constLast().point == second.constLast().point)
                 {
                     Reverse(second);
                 }
                 if (first.constLast().point != second.constFirst().point)
                 {
                     throw VException(tr("De curves hebben geen gemeenschappelijk eindpunt."));
                 }

                 // One smooth curve has one tangent in the joint. Take the one of the first curve.
                 VSplineNode joint = first.takeLast();
                 joint.length2 = second.constFirst().length2;
                 joint.angle2 = QStringLiteral("%1 + 180").arg(joint.angle1);
                 second.removeFirst();
                 edit.SplinePath(first + QVector<VSplineNode>{joint} + second);
                 edit.HideCurves({curve1, curve2});
                 result = tr("Was de overgang een knik, dan loopt de curve daar nu vloeiend door.");
             });
        return result;
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::SectionSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.fields = {PointField(QStringLiteral("p1"), tr("Lijn: beginpunt"), true),
                   PointField(QStringLiteral("p2"), tr("Lijn: eindpunt"), true),
                   {QStringLiteral("curve"), tr("Of een curve"), VFieldType::Curve, {}, {}, true},
                   PointField(QStringLiteral("point"), tr("Splitsen bij punt"), true),
                   FormulaField(QStringLiteral("distance"), tr("Of op afstand vanaf het begin"), QStringLiteral("1"))};
    spec.apply = [this](const Values &values) -> QString
    {
        Edit(tr("lijn splitsen"),
             [this, &values](VPatternEdit &edit)
             {
                 const quint32 point = values.OptionalId(QStringLiteral("point"));
                 const QString distance = values.Formula(QStringLiteral("distance"));
                 if (const quint32 curve = values.OptionalId(QStringLiteral("curve")); curve != NULL_ID)
                 {
                     QString length = distance;
                     if (point != NULL_ID)
                     {
                         const auto object = m_host.data->GeometricObject<VAbstractCurve>(curve);
                         const qreal pixels = object->GetLengthByPoint(Position(point));
                         if (pixels <= 0 || !object->IsPointOnCurve(Position(point)))
                         {
                             throw VException(tr("Het punt ligt niet op de curve."));
                         }
                         length = QString::number(ToUnit(pixels), 'f', 5);
                     }
                     edit.CutCurve(curve, length);
                     edit.HideCurves({curve});
                     return;
                 }

                 const quint32 p1 = values.Id(QStringLiteral("p1"));
                 const quint32 p2 = values.Id(QStringLiteral("p2"));
                 RequireDifferent(p1, p2);
                 const quint32 middle = point == NULL_ID ? edit.AlongLine(p1, p2, distance) : point;
                 edit.RemoveLine(p1, p2);
                 edit.Line(p1, middle);
                 edit.Line(middle, p2);
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::AdjustSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr(
        "Verlengt of verkort twee lijnen tot hun snijpunt. Van elke lijn blijft het eerste punt staan en komt "
        "het tweede uiteinde op het snijpunt.");
    spec.fields = {PointField(QStringLiteral("a1"), tr("Lijn 1: vast punt")),
                   PointField(QStringLiteral("a2"), tr("Lijn 1: uiteinde")),
                   PointField(QStringLiteral("b1"), tr("Lijn 2: vast punt")),
                   PointField(QStringLiteral("b2"), tr("Lijn 2: uiteinde"))};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 a1 = values.Id(QStringLiteral("a1"));
        const quint32 a2 = values.Id(QStringLiteral("a2"));
        const quint32 b1 = values.Id(QStringLiteral("b1"));
        const quint32 b2 = values.Id(QStringLiteral("b2"));
        QPointF crossing;
        if (QLineF(Position(a1), Position(a2)).intersects(QLineF(Position(b1), Position(b2)), &crossing)
            == QLineF::NoIntersection)
        {
            throw VException(tr("De lijnen lopen evenwijdig en hebben geen snijpunt."));
        }
        Edit(tr("lijnen tot snijpunt"),
             [a1, a2, b1, b2](VPatternEdit &edit)
             {
                 const quint32 corner = edit.LineIntersect(a1, a2, b1, b2);
                 edit.RemoveLine(a1, a2);
                 edit.RemoveLine(b1, b2);
                 edit.Line(a1, corner);
                 edit.Line(b1, corner);
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::DeletionSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr("Een punt of curve is alleen te verwijderen als niets anders ervan afhangt.");
    spec.fields = {Choice(QStringLiteral("what"),
                          tr("Verwijderen"),
                          {tr("Punten en curves"),
                           tr("Rechte lijn tussen twee punten"),
                           tr("Alle knipjes van een deel"),
                           tr("Tekst van een deel")}),
                   {QStringLiteral("objects"), tr("Punten en curves"), VFieldType::Objects, {}, {}, true},
                   PointField(QStringLiteral("p1"), tr("Lijn: eerste punt"), true),
                   PointField(QStringLiteral("p2"), tr("Lijn: tweede punt"), true),
                   {QStringLiteral("piece"), tr("Patroondeel"), VFieldType::Piece, {}, {}, true}};
    spec.apply = [this](const Values &values) -> QString
    {
        switch (values.Choice(QStringLiteral("what")))
        {
            case 1:
                RequireDifferent(values.Id(QStringLiteral("p1")), values.Id(QStringLiteral("p2")));
                Edit(tr("lijn verwijderen"),
                     [&values](VPatternEdit &edit)
                     { edit.RemoveLine(values.Id(QStringLiteral("p1")), values.Id(QStringLiteral("p2"))); });
                return {};
            case 2:
                EditPiece(values.Id(QStringLiteral("piece")),
                          tr("knipjes verwijderen"),
                          [](VPiece &piece)
                          {
                              for (int i = 0; i < piece.GetPath().CountNodes(); ++i)
                              {
                                  piece.GetPath()[i].SetPassmark(false);
                              }
                          });
                return {};
            case 3:
                EditPiece(values.Id(QStringLiteral("piece")),
                          tr("tekst verwijderen"),
                          [](VPiece &piece)
                          {
                              piece.GetPieceLabelData().SetEnabled(false);
                              piece.GetPatternLabelData().SetEnabled(false);
                          });
                return {};
            default:
                break;
        }

        const QVector<quint32> objects = values.Ids(QStringLiteral("objects"));
        if (objects.isEmpty())
        {
            throw VException(tr("Kies minstens één punt of curve."));
        }
        QStringList used;
        QVector<quint32> removable;
        for (const quint32 id : objects)
        {
            const auto *tool = qobject_cast<VInteractiveTool *>(VAbstractPattern::getTool(id));
            tool != nullptr && tool->IsRemovable() == RemoveStatus::Removable ? removable.append(id)
                                                                              : used.append(Name(id));
        }
        if (!removable.isEmpty())
        {
            Edit(tr("verwijderen"),
                 [&removable](VPatternEdit &edit)
                 {
                     for (const quint32 id : removable)
                     {
                         if (const QDomElement element = edit.Find(id); !element.isNull())
                         {
                             edit.Calculation().removeChild(element);
                             edit.RemoveIncrement(VEvolution::RuleVariable(id, true));
                             edit.RemoveIncrement(VEvolution::RuleVariable(id, false));
                         }
                     }
                 });
        }
        return used.isEmpty() ? QString()
                              : tr("Niet verwijderd, want nog in gebruik: %1").arg(used.join(QStringLiteral(", ")));
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::HandleSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr(
        "Toevoegen: maakt van een rechte lijn een curve met twee buigpunten. Verwijderen: maakt een curve weer "
        "recht tussen haar punten.");
    spec.fields = {Choice(QStringLiteral("way"),
                          tr("Actie"),
                          {tr("Buigpunten toevoegen"), tr("Buigpunten verwijderen")}),
                   PointField(QStringLiteral("p1"), tr("Lijn: beginpunt"), true),
                   PointField(QStringLiteral("p2"), tr("Lijn: eindpunt"), true),
                   {QStringLiteral("curve"), tr("Curve (bij verwijderen)"), VFieldType::Curve, {}, {}, true}};
    spec.apply = [this](const Values &values) -> QString
    {
        if (values.Choice(QStringLiteral("way")) == 0)
        {
            const quint32 p1 = values.Id(QStringLiteral("p1"));
            const quint32 p2 = values.Id(QStringLiteral("p2"));
            RequireDifferent(p1, p2);
            Edit(tr("buigpunten toevoegen"),
                 [this, p1, p2](VPatternEdit &edit)
                 {
                     edit.RemoveLine(p1, p2);
                     // Plain numbers, so that the user can drag the handles.
                     const QLineF line(Position(p1), Position(p2));
                     const QString length = QString::number(ToUnit(line.length() / 3), 'f', 4);
                     VSplineNode first;
                     first.point = p1;
                     first.angle2 = QString::number(line.angle(), 'f', 4);
                     first.length2 = length;
                     VSplineNode last;
                     last.point = p2;
                     last.angle1 = QString::number(std::fmod(line.angle() + 180, 360), 'f', 4);
                     last.length1 = length;
                     edit.SplinePath({first, last});
                 });
            return tr("Sleep aan de buigpunten van de curve, of gebruik Reshape.");
        }

        const quint32 curve = values.Id(QStringLiteral("curve"));
        Edit(tr("buigpunten verwijderen"),
             [curve](VPatternEdit &edit)
             {
                 QDomElement element = edit.Find(curve);
                 const QString type = element.attribute(AttrType);
                 if (type != QLatin1String("simpleInteractive") && type != QLatin1String("pathInteractive"))
                 {
                     throw VException(tr("Deze curve heeft geen eigen buigpunten."));
                 }
                 QDomElement target = type == QLatin1String("simpleInteractive")
                                          ? element
                                          : element.firstChildElement(TagPathPoint);
                 while (!target.isNull())
                 {
                     target.setAttribute(AttrLength1, QStringLiteral("0"));
                     target.setAttribute(AttrLength2, QStringLiteral("0"));
                     target = target == element ? QDomElement() : target.nextSiblingElement(TagPathPoint);
                 }
             });
        return {};
    };
    return spec;
}

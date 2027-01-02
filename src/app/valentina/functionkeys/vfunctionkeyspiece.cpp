/************************************************************************
 **
 **  @file   vfunctionkeyspiece.cpp
 **  @date   January 2, 2027
 **
 **  @brief  Function keys F4 - F5: pieces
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

#include <QAction>
#include <QLineF>
#include <QPolygonF>
#include <QtMath>

#include "../ifc/ifcdef.h"
#include "../vgeometry/vabstractcurve.h"
#include "../vgeometry/vpointf.h"
#include "../vmisc/exception/vexception.h"
#include "../vmisc/vabstractvalapplication.h"
#include "../vpatterndb/floatItemData/vgrainlinedata.h"
#include "../vpatterndb/floatItemData/vpiecelabeldata.h"
#include "../vpatterndb/vcontainer.h"
#include "../vpatterndb/vpiece.h"
#include "../vpatterndb/vpiecenode.h"
#include "../vpatterndb/vpiecepath.h"
#include "../xml/vpattern.h"
#include "vassemblydialogs.h"
#include "vpatternedit.h"

namespace
{
//---------------------------------------------------------------------------------------------------------------------
auto Choice(const QString &key, const QString &label, const QStringList &options, int value = 0) -> VFunctionField
{
    return {key, label, VFieldType::Choice, value, options, false};
}

//---------------------------------------------------------------------------------------------------------------------
auto TextField(const QString &key, const QString &label) -> VFunctionField
{
    return {key, label, VFieldType::Text, {}, {}, true};
}

//---------------------------------------------------------------------------------------------------------------------
auto Line(const QString &name, const QVector<quint32> &points) -> VContourPath
{
    VContourPath path;
    path.name = name;
    for (const quint32 point : points)
    {
        path.items.append(VContourEdit::NewPoint(point));
    }
    return path;
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Angle between -180 and 180 degrees. */
auto Normalized(qreal angle) -> qreal
{
    angle = std::fmod(angle, 360);
    if (angle > 180)
    {
        angle -= 360;
    }
    return angle <= -180 ? angle + 360 : angle;
}

//---------------------------------------------------------------------------------------------------------------------
void RequirePositive(const VFunctionValues &values, const QString &key, const QString &label)
{
    if (values.Number(key) <= 0)
    {
        throw VException(VFunctionKeys::tr("%1 moet groter dan nul zijn.").arg(label));
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto PieceName(const VFunctionValues &values) -> QString
{
    const QString name = values.Text(QStringLiteral("name")).trimmed();
    if (name.isEmpty())
    {
        throw VException(VFunctionKeys::tr("Geef het nieuwe patroondeel een naam."));
    }
    return name;
}

//---------------------------------------------------------------------------------------------------------------------
void Notched(VContourItems &items)
{
    items.first().notch = true;
    items.last().notch = true;
}
} // namespace

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreateF4()
{
    AddTab(tr("F4 Industrialization"));
    AddForm(QStringLiteral("Seam / Line Seam"),
            tr("Voegt een constante of variabele naadwaarde toe aan het patroondeel of aan één naad."),
            [this]() { return SeamSpec(); });
    AddForm(QStringLiteral("Corner"),
            tr("Bepaalt de hoekafwerking van de naad: verstek, recht of ingevouwen (zoomhoek)."),
            [this]() { return CornerSpec(); });
    AddForm(QStringLiteral("Grain Line (DFA)"),
            tr("Plaatst de draadrichtinglijn in het patroondeel."),
            [this]() { return GrainLineSpec(); });
    AddExisting(
        QStringLiteral("Piece Extraction"),
        tr("Kiest een vlak uit de basisconstructie en maakt er een los patroondeel van. Klik de punten en curves "
           "met de klok mee aan."),
        QStringLiteral("extraction"));
    AddForm(QStringLiteral("Cut Piece"),
            tr("Snijdt een patroondeel langs een interne lijn in twee losse delen."),
            [this]() { return CutPieceSpec(); });
    AddForm(QStringLiteral("Exchange"),
            tr("Wisselt de snijlijn met de naailijn om, bijvoorbeeld voor DXF-bestanden."),
            [this]() { return ExchangeSpec(); });
    AddForm(QStringLiteral("Text / Title Block"),
            tr("Voegt de naam, referenties en benodigde aantallen toe aan het patroondeel."),
            [this]() { return TextSpec(); });
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::SeamSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr(
        "Zonder punten geldt de naadwaarde voor het hele deel. Kies twee punten voor één naad, met de klok mee. "
        "Met een andere waarde aan het einde loopt de naad gelijkmatig toe.");
    spec.fields = {PieceField(),
                   NodeField(QStringLiteral("from"), tr("Naad van punt"), true),
                   NodeField(QStringLiteral("to"), tr("tot punt"), true),
                   FormulaField(QStringLiteral("width"), tr("Naadwaarde"), QStringLiteral("1")),
                   FormulaField(QStringLiteral("width2"), tr("Naadwaarde aan het einde"), QString(), true),
                   {QStringLiteral("clear"),
                    tr("Bij een heel deel: aparte naadwaarden wissen"),
                    VFieldType::Check,
                    false,
                    {},
                    false}};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 id = values.Id(QStringLiteral("piece"));
        const quint32 from = values.OptionalId(QStringLiteral("from"));
        const quint32 to = values.OptionalId(QStringLiteral("to"));
        const QString width = values.Formula(QStringLiteral("width"));
        const QString width2 = values.Formula(QStringLiteral("width2"));
        if (values.Number(QStringLiteral("width")) < 0
            || (!width2.isEmpty() && values.Number(QStringLiteral("width2")) < 0))
        {
            throw VException(tr("De naadwaarde mag niet negatief zijn."));
        }
        if ((from == NULL_ID) != (to == NULL_ID) || (from != NULL_ID && from == to))
        {
            throw VException(tr("Kies twee verschillende punten voor één naad, of geen punten voor het hele deel."));
        }

        EditPiece(id,
                  tr("naadwaarde"),
                  [this, &values, id, from, to, &width, &width2](VPiece &piece)
                  {
                      piece.SetSeamAllowance(true);
                      VPiecePath &path = piece.GetPath();
                      if (from == NULL_ID)
                      {
                          piece.SetFormulaSAWidth(width, values.Number(QStringLiteral("width")));
                          if (values.Check(QStringLiteral("clear")))
                          {
                              for (int i = 0; i < path.CountNodes(); ++i)
                              {
                                  path[i].SetFormulaSABefore(currentSeamAllowance);
                                  path[i].SetFormulaSAAfter(currentSeamAllowance);
                              }
                          }
                          return;
                      }

                      const qreal total = VSeam::Length(VSeam::Points(m_host.data, id, from, to, false));
                      const auto Width = [&width, &width2, total, this, id, from](quint32 node) -> QString
                      {
                          if (width2.isEmpty())
                          {
                              return width;
                          }
                          const qreal part = node == from
                                                 ? 0
                                                 : VSeam::Length(VSeam::Points(m_host.data, id, from, node, false))
                                                       / total;
                          return QStringLiteral("(%1) + ((%2) - (%1))*%3").arg(width, width2).arg(part, 0, 'f', 5);
                      };
                      const int count = static_cast<int>(path.CountNodes());
                      for (int i = path.indexOfNode(from);; i = (i + 1) % count)
                      {
                          VPieceNode node = path.at(i);
                          const quint32 nodeId = node.GetId();
                          if (node.GetTypeTool() == Tool::NodePoint)
                          {
                              if (nodeId != from)
                              {
                                  node.SetFormulaSABefore(Width(nodeId));
                              }
                              if (nodeId != to)
                              {
                                  node.SetFormulaSAAfter(Width(nodeId));
                              }
                              path[i] = node;
                          }
                          if (nodeId == to)
                          {
                              break;
                          }
                      }
                  });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::CornerSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.fields = {PieceField(),
                   NodeField(QStringLiteral("node"), tr("Hoekpunt")),
                   Choice(QStringLiteral("type"),
                          tr("Hoekafwerking"),
                          {tr("Verstek (standaard)"),
                           tr("Doorlopend tot het snijpunt met de naad"),
                           tr("Ingevouwen zoomhoek, eerste zijde"),
                           tr("Ingevouwen zoomhoek, tweede zijde"),
                           tr("Recht op de eerste zijde"),
                           tr("Recht op de tweede zijde")})};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 node = values.Id(QStringLiteral("node"));
        EditPiece(values.Id(QStringLiteral("piece")),
                  tr("hoekafwerking"),
                  [&values, node](VPiece &piece)
                  {
                      piece.GetPath()[piece.GetPath().indexOfNode(node)].SetAngleType(
                          static_cast<PieceNodeAngle>(values.Choice(QStringLiteral("type"))));
                  });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::GrainLineSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.fields = {PieceField(),
                   FormulaField(QStringLiteral("angle"), tr("Hoek (90 = recht omhoog)"), QStringLiteral("90")),
                   FormulaField(QStringLiteral("length"), tr("Lengte"), QStringLiteral("15")),
                   Choice(QStringLiteral("arrow"),
                          tr("Pijlen"),
                          {tr("Twee kanten"), tr("Alleen boven"), tr("Alleen onder"), tr("Vier kanten (kruis)")}),
                   {QStringLiteral("visible"), tr("Draadrichting tonen"), VFieldType::Check, true, {}, false}};
    spec.apply = [this](const Values &values) -> QString
    {
        RequirePositive(values, QStringLiteral("length"), tr("De lengte"));
        EditPiece(values.Id(QStringLiteral("piece")),
                  tr("draadrichting"),
                  [this, &values](VPiece &piece)
                  {
                      VGrainlineData &grainline = piece.GetGrainlineGeometry();
                      grainline.SetEnabled(values.Check(QStringLiteral("visible")));
                      grainline.SetVisible(values.Check(QStringLiteral("visible")));
                      grainline.SetRotation(values.Formula(QStringLiteral("angle")));
                      grainline.SetLength(values.Formula(QStringLiteral("length")));
                      grainline.SetArrowType(
                          static_cast<GrainlineArrowDirection>(values.Choice(QStringLiteral("arrow"))));
                      // Pins fix the position and the angle. The form sets those itself.
                      grainline.SetCenterPin(NULL_ID);
                      grainline.SetTopPin(NULL_ID);
                      grainline.SetBottomPin(NULL_ID);
                      const qreal length = VAbstractValApplication::VApp()->toPixel(
                          values.Number(QStringLiteral("length")));
                      const QPointF center = piece.MainPathPath(m_host.data).boundingRect().center();
                      const QLineF half = QLineF::fromPolar(length / 2, values.Number(QStringLiteral("angle")));
                      grainline.SetPos(center - half.p2());
                  });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ExchangeSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr(
        "Wisselt de snijlijn en de naailijn om. De getekende lijn is daarna de snijlijn (naad zit erin), of weer "
        "de naailijn (naad komt erbij).");
    spec.fields = {PieceField()};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 id = values.Id(QStringLiteral("piece"));
        const VPiece piece = m_host.data->GetPiece(id);
        if (!piece.IsSeamAllowance())
        {
            throw VException(tr("Dit deel heeft geen naad. Voeg die eerst toe met Seam."));
        }
        const bool builtIn = !piece.IsSeamAllowanceBuiltIn();
        EditPiece(id,
                  tr("snijlijn en naailijn wisselen"),
                  [builtIn](VPiece &newPiece) { newPiece.SetSeamAllowanceBuiltIn(builtIn); });
        return builtIn ? tr("De getekende lijn is nu de snijlijn.") : tr("De getekende lijn is nu de naailijn.");
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::TextSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr("Lege velden blijven ongewijzigd. Zet in de extra regels een | tussen twee regels.");
    spec.fields = {PieceField(),
                   TextField(QStringLiteral("name"), tr("Naam")),
                   TextField(QStringLiteral("letter"), tr("Letter of nummer")),
                   TextField(QStringLiteral("reference"), tr("Referentie")),
                   FormulaField(QStringLiteral("quantity"), tr("Aantal"), QString(), true),
                   TextField(QStringLiteral("lines"), tr("Extra regels")),
                   Choice(QStringLiteral("fold"), tr("Aan de stofvouw"), {tr("ongewijzigd"), tr("nee"), tr("ja")}),
                   {QStringLiteral("standard"),
                    tr("Standaardblok: naam, letter, referentie, aantal"),
                    VFieldType::Check,
                    true,
                    {},
                    false}};
    spec.apply = [this](const Values &values) -> QString
    {
        const QString quantityText = values.Formula(QStringLiteral("quantity"));
        const int quantity = quantityText.isEmpty() ? 1 : qRound(values.Number(QStringLiteral("quantity")));
        if (quantity < 1 || quantity > 999)
        {
            throw VException(tr("Het aantal moet tussen 1 en 999 liggen."));
        }
        EditPiece(values.Id(QStringLiteral("piece")),
                  tr("tekstblok"),
                  [&values, &quantityText, quantity](VPiece &piece)
                  {
                      const auto Value = [&values](const QString &key) { return values.Text(key).trimmed(); };
                      if (const QString name = Value(QStringLiteral("name")); !name.isEmpty())
                      {
                          piece.SetName(name);
                      }
                      VPieceLabelData &label = piece.GetPieceLabelData();
                      if (const QString letter = Value(QStringLiteral("letter")); !letter.isEmpty())
                      {
                          label.SetLetter(letter);
                      }
                      if (const QString reference = Value(QStringLiteral("reference")); !reference.isEmpty())
                      {
                          label.SetAnnotation(reference);
                      }
                      if (!quantityText.isEmpty())
                      {
                          label.SetQuantity(static_cast<quint16>(quantity));
                      }
                      if (const int fold = values.Choice(QStringLiteral("fold")); fold != 0)
                      {
                          label.SetOnFold(fold == 2);
                      }

                      QVector<VLabelTemplateLine> lines;
                      const auto AddLine = [&lines](const QString &text, bool bold)
                      {
                          VLabelTemplateLine line;
                          line.line = text;
                          line.bold = bold;
                          line.alignment = static_cast<int>(Qt::AlignHCenter);
                          lines.append(line);
                      };
                      if (values.Check(QStringLiteral("standard")))
                      {
                          AddLine(QStringLiteral("%pName%"), true);
                          if (!label.GetLetter().isEmpty())
                          {
                              AddLine(QStringLiteral("%pLetter%"), false);
                          }
                          if (!label.GetAnnotation().isEmpty())
                          {
                              AddLine(QStringLiteral("%pAnnotation%"), false);
                          }
                          AddLine(tr("%pQuantity% X knippen"), false);
                          if (label.IsOnFold())
                          {
                              AddLine(tr("aan de stofvouw"), false);
                          }
                      }
                      else
                      {
                          lines = label.GetLabelTemplate();
                      }
                      const QString extra = Value(QStringLiteral("lines"));
                      const QStringList extraLines = extra.isEmpty() ? QStringList() : extra.split(QChar('|'));
                      for (const QString &line : extraLines)
                      {
                          AddLine(line.trimmed(), false);
                      }
                      label.SetLabelTemplate(lines);
                      label.SetEnabled(true);
                  });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CheckSplit(const VContourEdit &contour, int a, int b)
{
    const int count = static_cast<int>(contour.Items().size());
    if (a == b || contour.Range(a, b).size() < 2 || count < 3)
    {
        throw VException(tr("Kies twee verschillende punten van de contour."));
    }
    const auto Straight = [&contour](int first, int last) -> bool
    {
        const VContourItems items = contour.Range(first, last);
        return items.size() == 2;
    };
    if (Straight(a, b) || Straight(b, a))
    {
        throw VException(tr("Tussen deze punten ligt geen vlak. Kies twee punten die niet naast elkaar liggen."));
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::SplitContour(VPatternEdit &edit, const VContourEdit &contour, int a, int b) const -> Parts
{
    Parts parts;
    parts.first = contour.Range(a, b);
    parts.second = contour.Range(b, a);
    const quint32 pointA = contour.Items().at(a).object;
    const quint32 pointB = contour.Items().at(b).object;
    parts.axis = AngleVariable(edit, pointA, pointB);
    const QPointF start = Position(pointA);
    parts.axisAngle = QLineF(start, Position(pointB)).angle();
    const QPointF center = VContourEdit::Center(contour.Polygon(parts.second));
    parts.side = Normalized(QLineF(start, center).angle() - parts.axisAngle) >= 0 ? 1 : -1;

    // The new edges in the opening run across the line.
    const QString seamA = contour.CrossSeam(a, parts.axisAngle);
    const QString seamB = contour.CrossSeam(b, parts.axisAngle);
    parts.first.first().before = seamA;
    parts.second.last().after = seamA;
    parts.first.last().after = seamB;
    parts.second.first().before = seamB;
    return parts;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::CutPieceSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr(
        "Snijdt het deel door van punt naar punt op de contour. Kies een interne lijn om die vorm te volgen. De "
        "twee nieuwe delen blijven aan de tekening gekoppeld.");
    spec.fields = {PieceField(),
                   NodeField(QStringLiteral("a"), tr("Snijlijn van punt")),
                   NodeField(QStringLiteral("b"), tr("naar punt")),
                   {QStringLiteral("path"), tr("Langs interne lijn"), VFieldType::InternalPath, {}, {}, true},
                   OriginalField()};
    spec.apply = [this](const Values &values) -> QString
    {
        Edit(tr("deel doorsnijden"),
             [this, &values](VPatternEdit &edit)
             {
                 const quint32 id = values.Id(QStringLiteral("piece"));
                 VContourEdit contour(edit, m_host.doc, m_host.data, id);
                 const int a = contour.IndexOf(values.Id(QStringLiteral("a")));
                 const int b = contour.IndexOf(values.Id(QStringLiteral("b")));
                 CheckSplit(contour, a, b);
                 VContourItems first = contour.Range(a, b);
                 VContourItems second = contour.Range(b, a);
                 // The new edge gets the normal seam allowance of the piece.
                 for (VContourItems *part : {&first, &second})
                 {
                     part->first().before = currentSeamAllowance;
                     part->last().after = currentSeamAllowance;
                 }

                 VContourItems via;
                 QString viaName;
                 if (const quint32 path = values.OptionalId(QStringLiteral("path")); path != NULL_ID)
                 {
                     viaName = m_host.data->GetPiecePath(path).GetName();
                     for (const VContourPath &item : contour.Paths())
                     {
                         if (item.name == viaName)
                         {
                             via = item.items;
                         }
                     }
                     const QVector<QPointF> points = contour.Polygon(via);
                     if (points.isEmpty())
                     {
                         throw VException(tr("De interne lijn is leeg."));
                     }
                     const QPointF start = Position(contour.Items().at(a).object);
                     const QPointF end = Position(contour.Items().at(b).object);
                     if (QLineF(points.constFirst(), start).length() > QLineF(points.constLast(), start).length())
                     {
                         via = VContourEdit::Reversed(via);
                     }
                     // The ends of the line can be the contour points themselves.
                     while (!via.isEmpty() && !via.constFirst().curve
                            && QLineF(Position(via.constFirst().object), start).length() < 1)
                     {
                         via.removeFirst();
                     }
                     while (!via.isEmpty() && !via.constLast().curve
                            && QLineF(Position(via.constLast().object), end).length() < 1)
                     {
                         via.removeLast();
                     }
                 }

                 const QVector<QPointF> polygon = contour.Polygon(first + VContourEdit::Reversed(via));
                 QVector<VContourPath> firstPaths = contour.PathsInside(polygon);
                 QVector<VContourPath> secondPaths = contour.PathsInside(contour.Polygon(second + via));
                 const auto RemoveVia = [&viaName](QVector<VContourPath> &paths)
                 {
                     for (int i = static_cast<int>(paths.size()) - 1; i >= 0; --i)
                     {
                         if (!viaName.isEmpty() && paths.at(i).name == viaName)
                         {
                             paths.removeAt(i);
                         }
                     }
                 };
                 RemoveVia(firstPaths);
                 RemoveVia(secondPaths);

                 const QString name = m_host.data->GetPiece(id).GetName();
                 contour.CreatePiece(name + QStringLiteral(" 1"), first + VContourEdit::Reversed(via), firstPaths);
                 contour.CreatePiece(name + QStringLiteral(" 2"), second + via, secondPaths);
                 if (values.Check(QStringLiteral("hide")))
                 {
                     contour.SetInLayout(false);
                 }
             });
        return tr("Er zijn twee nieuwe delen gemaakt.");
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreateF5()
{
    AddTab(tr("F5 Derived Pieces"));
    AddForm(QStringLiteral("Symmetrized Piece"),
            tr("Klapt een half patroondeel open over de vouwlijn tot een compleet deel. Wijzigingen werken automatisch "
               "door."),
            [this]() { return SymmetrizedSpec(); });
    AddForm(QStringLiteral("Dart"),
            tr("Maakt een figuurnaad, tekent het dakje, of vouwt hem dicht of verplaatst hem."),
            [this]() { return DartSpec(); });
    AddForm(QStringLiteral("Pleat"),
            tr("Maakt een enkele plooi, stolpplooi of platte plooi, met vouwlijnen en naaduitloop."),
            [this]() { return PleatSpec(); });
    AddForm(QStringLiteral("Slash && Spread"),
            tr("Knipt het patroondeel in en opent het: scharnierend (Pivot) of evenwijdig (Parallel)."),
            [this]() { return SlashSpec(); });
    AddForm(QStringLiteral("Folds"),
            tr("Maakt een vouw (zoom of beleg) of vouwt een deel open."),
            [this]() { return FoldSpec(); });
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::SymmetrizedSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr("Kies de twee eindpunten van de vouwlijn. Die moeten op de contour naast elkaar liggen.");
    spec.fields = {PieceField(),
                   NodeField(QStringLiteral("a"), tr("Vouwlijn: eerste punt"), true),
                   NodeField(QStringLiteral("b"), tr("Vouwlijn: tweede punt"), true),
                   Choice(QStringLiteral("way"), tr("Actie"), {tr("Openklappen"), tr("Weer een half deel maken")})};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 id = values.Id(QStringLiteral("piece"));
        if (values.Choice(QStringLiteral("way")) == 1)
        {
            EditPiece(id,
                      tr("half deel"),
                      [](VPiece &piece)
                      {
                          piece.SetMirrorLineStartPoint(NULL_ID);
                          piece.SetMirrorLineEndPoint(NULL_ID);
                          piece.SetShowFullPiece(false);
                      });
            return {};
        }

        const quint32 a = values.Id(QStringLiteral("a"));
        const quint32 b = values.Id(QStringLiteral("b"));
        if (!m_host.data->GetPiece(id).GetPath().OnEdge(a, b))
        {
            throw VException(tr("De twee punten moeten op de contour direct naast elkaar liggen."));
        }
        EditPiece(id,
                  tr("symmetrisch deel"),
                  [a, b](VPiece &piece)
                  {
                      piece.SetMirrorLineStartPoint(a);
                      piece.SetMirrorLineEndPoint(b);
                      piece.SetShowFullPiece(true);
                  });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::DartSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr(
        "<b>Create</b>: een figuurnaad op punt A, of op een afstand ervan, of tussen punt A en punt B. "
        "<b>Cap</b>: het dakje voor de punt A (de punt van de figuurnaad). <b>Close</b> en <b>Pivot</b>: kies als "
        "punt A de punt van de figuurnaad en als punt B de plek op de contour waar hij opengaat.");
    spec.fields
        = {PieceField(),
           Choice(QStringLiteral("way"),
                  tr("Actie"),
                  {QStringLiteral("Create"), QStringLiteral("Cap"), QStringLiteral("Close"), QStringLiteral("Pivot")}),
           NodeField(QStringLiteral("a"), tr("Punt A")),
           NodeField(QStringLiteral("b"), tr("Punt B"), true),
           FormulaField(QStringLiteral("distance"), tr("Create: afstand vanaf A, met de klok mee"), QStringLiteral("0")),
           FormulaField(QStringLiteral("width"), tr("Create: wijdte"), QStringLiteral("2")),
           FormulaField(QStringLiteral("depth"), tr("Create: lengte"), QStringLiteral("10")),
           PointField(QStringLiteral("apex"), tr("Create: bestaand punt als figuurnaadpunt"), true),
           Choice(QStringLiteral("fold"),
                  tr("Cap: vouwen naar"),
                  {tr("de kant voor de figuurnaad"), tr("de kant na de figuurnaad")}),
           FormulaField(QStringLiteral("percent"), tr("Pivot: verplaatsen (%)"), QStringLiteral("50")),
           {QStringLiteral("flare"),
            tr("Close: nieuwe opening laten uitlopen, zonder figuurnaad"),
            VFieldType::Check,
            false,
            {},
            false},
           NameField(tr("Afgeleid deel")),
           OriginalField()};
    spec.apply = [this](const Values &values) -> QString
    {
        switch (values.Choice(QStringLiteral("way")))
        {
            case 0:
                CreateDart(values);
                break;
            case 1:
                CapDart(values);
                break;
            case 2:
                PivotDart(values, true);
                break;
            default:
                PivotDart(values, false);
                break;
        }
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreateDart(const Values &values)
{
    const QString width = values.Formula(QStringLiteral("width"));
    const qreal widthValue = values.Number(QStringLiteral("width"));
    const qreal distance = values.Number(QStringLiteral("distance"));
    Edit(tr("figuurnaad"),
         [this, &values, &width, widthValue, distance](VPatternEdit &edit)
         {
             edit.SetHelpers(true);
             VContourEdit contour(edit, m_host.doc, m_host.data, values.Id(QStringLiteral("piece")));
             const int a = contour.IndexOf(values.Id(QStringLiteral("a")));
             const quint32 second = values.OptionalId(QStringLiteral("b"));
             quint32 leg1 = NULL_ID;
             quint32 leg2 = NULL_ID;
             int b = a;
             if (second != NULL_ID)
             {
                 b = contour.IndexOf(second);
                 CheckDartLegs(contour, a, b);
                 leg1 = contour.Items().at(a).object;
                 leg2 = contour.Items().at(b).object;
             }
             else
             {
                 RequirePositive(values, QStringLiteral("width"), tr("De wijdte"));
                 const QString half = QStringLiteral("(%1)/2").arg(width);
                 if (qFuzzyIsNull(distance))
                 {
                     leg1 = contour.EdgePoint(a, false, half, widthValue / 2);
                     leg2 = contour.EdgePoint(a, true, half, widthValue / 2);
                 }
                 else
                 {
                     if (distance - widthValue / 2 <= 0)
                     {
                         throw VException(tr("De figuurnaad steekt over punt A heen. Maak de afstand groter."));
                     }
                     const QString from = values.Formula(QStringLiteral("distance"));
                     leg1 = contour.EdgePoint(a,
                                              true,
                                              QStringLiteral("(%1) - %2").arg(from, half),
                                              distance - widthValue / 2);
                     leg2 = contour.EdgePoint(a,
                                              true,
                                              QStringLiteral("(%1) + %2").arg(from, half),
                                              distance + widthValue / 2);
                 }
             }

             quint32 apex = values.OptionalId(QStringLiteral("apex"));
             if (apex == NULL_ID)
             {
                 RequirePositive(values, QStringLiteral("depth"), tr("De lengte"));
                 // The inside is on the right hand when the contour runs clockwise. The y axis points down.
                 const QVector<QPointF> polygon = contour.Polygon(contour.Items());
                 qreal area = 0;
                 for (int i = 0; i < polygon.size(); ++i)
                 {
                     const QPointF &p1 = polygon.at(i);
                     const QPointF &p2 = polygon.at((i + 1) % polygon.size());
                     area += p1.x() * p2.y() - p2.x() * p1.y();
                 }
                 const quint32 middle = edit.AlongLine(leg1, leg2, QStringLiteral("CurrentLength/2"));
                 apex = edit.Normal(middle, leg2, values.Formula(QStringLiteral("depth")), area > 0 ? 180 : 0);
             }

             VContourItem point1 = VContourEdit::NewPoint(leg1, true);
             VContourItem point2 = VContourEdit::NewPoint(leg2, true);
             const VContourItem top = VContourEdit::NewPoint(apex);
             if (second == NULL_ID && qFuzzyIsNull(distance))
             {
                 // The point that goes away knows the seam allowance of both edges.
                 point1.before = point1.after = VContourEdit::Seam(contour.Items().at(a), true);
                 point2.before = point2.after = VContourEdit::Seam(contour.Items().at(a), false);
             }
             VContourItems items;
             if (second != NULL_ID)
             {
                 items = contour.Range(b, a);
                 Notched(items);
                 items.append(top);
             }
             else if (qFuzzyIsNull(distance))
             {
                 const int count = static_cast<int>(contour.Items().size());
                 items = contour.Range((a + 1) % count, (a + count - 1) % count);
                 items.append({point1, top, point2});
             }
             else
             {
                 items = contour.Inserted(a, true, {point1, top, point2});
             }
             contour.ReplaceContour(items);
         });
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CheckDartLegs(const VContourEdit &contour, int a, int b)
{
    if (a == b || contour.Range(a, b).size() > contour.Range(b, a).size())
    {
        throw VException(tr("Kies de benen van de figuurnaad met de klok mee: eerst punt A, dan punt B."));
    }
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Index of the dart point. Checks that there are two points next to it. */
auto VFunctionKeys::DartApex(const VContourEdit &contour, quint32 node) -> int
{
    const int apex = contour.IndexOf(node);
    const int count = static_cast<int>(contour.Items().size());
    if (count < 5 || contour.Items().at((apex + 1) % count).curve
        || contour.Items().at((apex + count - 1) % count).curve)
    {
        throw VException(tr("Dit punt is geen punt van een figuurnaad: ervoor en erna moet een rechte lijn lopen."));
    }
    return apex;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CapDart(const Values &values)
{
    Edit(tr("dakje van figuurnaad"),
         [this, &values](VPatternEdit &edit)
         {
             edit.SetHelpers(true);
             VContourEdit contour(edit, m_host.doc, m_host.data, values.Id(QStringLiteral("piece")));
             const int top = DartApex(contour, values.Id(QStringLiteral("a")));
             const int count = static_cast<int>(contour.Items().size());
             const int first = (top + count - 1) % count;
             const int last = (top + 1) % count;
             const quint32 apex = contour.Items().at(top).object;
             const quint32 leg1 = contour.Items().at(first).object;
             const quint32 leg2 = contour.Items().at(last).object;

             // The cap is the mirror image of the seam over the leg that the dart is folded to.
             const bool before = values.Choice(QStringLiteral("fold")) == 0;
             const quint32 leg = before ? leg1 : leg2;
             const qreal width = ToUnit(QLineF(Position(leg1), Position(leg2)).length());
             const quint32 edge = contour.EdgePoint(before ? first : last,
                                                    !before,
                                                    LineVariable(edit, leg1, leg2) + QStringLiteral("/4"),
                                                    width / 4);
             const quint32 mirrored = edit.Operation(QStringLiteral("flippingByLine"),
                                                     {edge},
                                                     {{AttrP1Line, QString::number(apex)},
                                                      {AttrP2Line, QString::number(leg)}})
                                          .value(edge);
             const quint32 middle = edit.AlongLine(leg1, leg2, QStringLiteral("CurrentLength/2"));
             const quint32 cap = edit.LineIntersect(leg, mirrored, apex, middle);

             VContourItems items = contour.Range(last, first);
             Notched(items);
             items.append(VContourEdit::NewPoint(cap));
             contour.ReplaceContour(items,
                                    {Line(tr("Figuurnaad"), {leg1, apex, leg2}),
                                     Line(tr("Vouwlijn figuurnaad"), {cap, apex})});
         });
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::PivotDart(const Values &values, bool close)
{
    const qreal percent = close ? 100 : values.Number(QStringLiteral("percent"));
    if (percent <= 0 || percent > 100)
    {
        throw VException(tr("Het percentage moet tussen 0 en 100 liggen."));
    }
    close = close || qFuzzyCompare(percent, 100.0);
    const QString name = PieceName(values);

    Edit(tr("figuurnaad verplaatsen"),
         [this, &values, percent, close, &name](VPatternEdit &edit)
         {
             edit.SetHelpers(true);
             VContourEdit contour(edit, m_host.doc, m_host.data, values.Id(QStringLiteral("piece")));
             const int top = DartApex(contour, values.Id(QStringLiteral("a")));
             const int place = contour.IndexOf(values.Id(QStringLiteral("b")));
             const int count = static_cast<int>(contour.Items().size());
             const int first = (top + count - 1) % count;
             const int last = (top + 1) % count;
             if (place == top || place == first || place == last)
             {
                 throw VException(tr("Kies voor de nieuwe opening een punt buiten deze figuurnaad."));
             }

             const quint32 apex = contour.Items().at(top).object;
             const quint32 leg1 = contour.Items().at(first).object;
             const quint32 leg2 = contour.Items().at(last).object;
             const QString angle1 = AngleVariable(edit, apex, leg1);
             const QString angle2 = AngleVariable(edit, apex, leg2);
             const qreal raw = QLineF(Position(apex), Position(leg1)).angle()
                               - QLineF(Position(apex), Position(leg2)).angle();
             const int turns = qRound((Normalized(raw) - raw) / 360);
             const QString angle = QStringLiteral("(%1 - %2 + %3)*%4")
                                       .arg(angle1, angle2)
                                       .arg(turns * 360)
                                       .arg(percent / 100, 0, 'g', 8);

             // The part between the dart and the new opening turns around the dart point.
             const VContourItems turning = contour.Range(last, place);
             const VContourItems standing = contour.Range(place, first);
             QVector<QPointF> polygon = contour.Polygon(turning);
             polygon.append(Position(apex));
             const QVector<VContourPath> turningPaths = contour.PathsInside(polygon);
             polygon = contour.Polygon(standing);
             polygon.append(Position(apex));
             QVector<VContourPath> paths = contour.PathsInside(polygon);

             QVector<quint32> objects = VContourEdit::Objects(turning, turningPaths);
             objects.removeAll(apex);
             const QHash<quint32, quint32> ids = edit.Operation(QStringLiteral("rotation"),
                                                                objects,
                                                                {{AttrCenter, QString::number(apex)},
                                                                 {AttrAngle, angle}});
             paths += VContourEdit::Mapped(turningPaths, ids);

             VContourItems moved = VContourEdit::Mapped(turning, ids);
             VContourItems items = standing;
             items.first().before = VContourEdit::Seam(items.constFirst(), false);
             moved.last().after = VContourEdit::Seam(moved.constLast(), true);
             if (close)
             {
                 // The second leg lies on the first one now.
                 items.last().after = VContourEdit::Seam(moved.takeFirst(), false);
                 items.append(moved);
             }
             else
             {
                 items.append(VContourEdit::NewPoint(apex));
                 items.append(moved);
             }
             items.first().notch = true;
             items.last().notch = true;
             if (!close)
             {
                 // Two openings may not share their point: the seam allowance needs a piece that holds together there.
                 const quint32 middle = edit.AlongLine(standing.constFirst().object,
                                                       moved.constLast().object,
                                                       QStringLiteral("CurrentLength/2"));
                 const qreal gap = ToUnit(ToPixel(0.2, Unit::Cm));
                 items.append(VContourEdit::NewPoint(edit.AlongLine(apex, middle, QString::number(gap, 'f', 3))));
             }
             else if (!values.Check(QStringLiteral("flare")))
             {
                 items.append(VContourEdit::NewPoint(apex));
             }
             contour.CreatePiece(name, items, paths);
             if (values.Check(QStringLiteral("hide")))
             {
                 contour.SetInLayout(false);
             }
         });
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::PleatSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr(
        "De plooi loopt van punt A naar punt B op de contour. Het nieuwe deel krijgt de vouwlijnen, knipjes en "
        "een naadvorm die klopt als de plooi gevouwen is.");
    spec.fields = {PieceField(),
                   NodeField(QStringLiteral("a"), tr("Plooilijn van punt A")),
                   NodeField(QStringLiteral("b"), tr("naar punt B")),
                   Choice(QStringLiteral("type"),
                          tr("Soort"),
                          {tr("Single - enkele plooi, rechte naad"), tr("Box - stolpplooi"), tr("Knife - platte plooi")}),
                   FormulaField(QStringLiteral("depth"), tr("Diepte van de plooi"), QStringLiteral("3")),
                   Choice(QStringLiteral("fold"),
                          tr("Knife: vouwen naar"),
                          {tr("het deel van A naar B (met de klok mee)"), tr("het deel van B naar A")}),
                   NameField(tr("Deel met plooi")),
                   OriginalField()};
    spec.apply = [this](const Values &values) -> QString
    {
        RequirePositive(values, QStringLiteral("depth"), tr("De diepte"));
        PieceName(values);
        Edit(tr("plooi"), [this, &values](VPatternEdit &edit) { CreatePleat(edit, values); });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreatePleat(VPatternEdit &edit, const Values &values)
{
    edit.SetHelpers(true);
    VContourEdit contour(edit, m_host.doc, m_host.data, values.Id(QStringLiteral("piece")));
    const int a = contour.IndexOf(values.Id(QStringLiteral("a")));
    const int b = contour.IndexOf(values.Id(QStringLiteral("b")));
    CheckSplit(contour, a, b);
    const Parts parts = SplitContour(edit, contour, a, b);
    const quint32 pointA = contour.Items().at(a).object;
    const quint32 pointB = contour.Items().at(b).object;

    const int type = values.Choice(QStringLiteral("type"));
    const bool box = type == 1;
    const QString depth = QStringLiteral("(%1)").arg(values.Formula(QStringLiteral("depth")));
    const qreal depthValue = values.Number(QStringLiteral("depth"));
    const QString twice = QStringLiteral("2*") + depth;
    const QString total = box ? QStringLiteral("4*") + depth : twice;
    const QString away = QStringLiteral("%1 %2 90")
                             .arg(parts.axis, parts.side > 0 ? QStringLiteral("+") : QStringLiteral("-"));

    // Shape of the seam on the fold lines inside the pleat, seen from one end of the pleat.
    const auto Inside = [&](int index, bool start) -> QVector<quint32>
    {
        const quint32 end = contour.Items().at(index).object;
        // The first part lies after A and before B. The second part lies before A and after B.
        const auto First = [&]()
        {
            return contour.FoldedPoint(index, start, parts.axis, parts.axisAngle, depth, depthValue, -parts.side, twice);
        };
        if (type == 0)
        {
            return {edit.EndLine(end, depth, away)};
        }
        if (box)
        {
            return {First(),
                    edit.EndLine(end, twice, away),
                    contour.FoldedPoint(
                        index, !start, parts.axis, parts.axisAngle, depth, depthValue, parts.side, twice, false)};
        }
        return {values.Choice(QStringLiteral("fold")) == 0
                    ? First()
                    : contour.FoldedPoint(
                          index, !start, parts.axis, parts.axisAngle, depth, depthValue, parts.side, QString())};
    };
    const QVector<quint32> insideA = Inside(a, true);
    const QVector<quint32> insideB = Inside(b, false);

    const QVector<VContourPath> secondPaths = contour.PathsInside(contour.Polygon(parts.second));
    QVector<VContourPath> paths = contour.PathsInside(contour.Polygon(parts.first));
    const QHash<quint32, quint32> ids = edit.Operation(QStringLiteral("moving"),
                                                       VContourEdit::Objects(parts.second, secondPaths),
                                                       {{AttrLength, total},
                                                        {AttrAngle, away},
                                                        {AttrRotationAngle, QStringLiteral("0")},
                                                        {AttrCenter, QStringLiteral("0")}});
    paths += VContourEdit::Mapped(secondPaths, ids);

    paths.append(Line(tr("Plooi 1"), {pointA, pointB}));
    for (int i = 0; i < insideA.size(); ++i)
    {
        paths.append(Line(tr("Plooi %1").arg(i + 2), {insideA.at(i), insideB.at(i)}));
    }
    paths.append(Line(tr("Plooi %1").arg(insideA.size() + 2), {ids.value(pointA), ids.value(pointB)}));

    VContourItems items = parts.first;
    Notched(items);
    for (const quint32 point : insideB)
    {
        items.append(VContourEdit::NewPoint(point, true));
    }
    VContourItems second = VContourEdit::Mapped(parts.second, ids);
    Notched(second);
    items.append(second);
    for (auto i = insideA.crbegin(); i != insideA.crend(); ++i)
    {
        items.append(VContourEdit::NewPoint(*i, true));
    }

    contour.CreatePiece(PieceName(values), items, paths);
    if (values.Check(QStringLiteral("hide")))
    {
        contour.SetInLayout(false);
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::SlashSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr(
        "Knipt het deel in van punt A naar punt B op de contour. Pivot opent bij A en scharniert op B. Parallel "
        "opent overal even wijd.");
    spec.fields = {PieceField(),
                   NodeField(QStringLiteral("a"), tr("Inknippen van punt A (opent)")),
                   NodeField(QStringLiteral("b"), tr("naar punt B")),
                   Choice(QStringLiteral("type"),
                          tr("Openen"),
                          {tr("Pivot - scharnierend op B"), tr("Parallel - evenwijdig")}),
                   FormulaField(QStringLiteral("opening"), tr("Opening"), QStringLiteral("3")),
                   NameField(tr("Ingeknipt deel")),
                   OriginalField()};
    spec.apply = [this](const Values &values) -> QString
    {
        RequirePositive(values, QStringLiteral("opening"), tr("De opening"));
        PieceName(values);
        Edit(tr("inknippen en openen"),
             [this, &values](VPatternEdit &edit)
             {
                 edit.SetHelpers(true);
                 VContourEdit contour(edit, m_host.doc, m_host.data, values.Id(QStringLiteral("piece")));
                 const int a = contour.IndexOf(values.Id(QStringLiteral("a")));
                 const int b = contour.IndexOf(values.Id(QStringLiteral("b")));
                 CheckSplit(contour, a, b);
                 const Parts parts = SplitContour(edit, contour, a, b);
                 const quint32 pointA = contour.Items().at(a).object;
                 const quint32 pointB = contour.Items().at(b).object;
                 const bool pivot = values.Choice(QStringLiteral("type")) == 0;
                 const QString opening = values.Formula(QStringLiteral("opening"));

                 const QVector<VContourPath> secondPaths = contour.PathsInside(contour.Polygon(parts.second));
                 QVector<VContourPath> paths = contour.PathsInside(contour.Polygon(parts.first));
                 QVector<quint32> objects = VContourEdit::Objects(parts.second, secondPaths);
                 QHash<quint32, quint32> ids;
                 if (pivot)
                 {
                     if (values.Number(QStringLiteral("opening"))
                         >= 2 * ToUnit(QLineF(Position(pointA), Position(pointB)).length()))
                     {
                         throw VException(tr("De opening is te groot voor deze lijn."));
                     }
                     objects.removeAll(pointB);
                     const QString angle = QStringLiteral("%1radTodeg(2*asin((%2)/(2*%3)))")
                                               .arg(parts.side > 0 ? QStringLiteral("-") : QString(),
                                                    opening,
                                                    LineVariable(edit, pointA, pointB));
                     ids = edit.Operation(QStringLiteral("rotation"),
                                          objects,
                                          {{AttrCenter, QString::number(pointB)}, {AttrAngle, angle}});
                 }
                 else
                 {
                     const QString away = QStringLiteral("%1 %2 90")
                                              .arg(parts.axis,
                                                   parts.side > 0 ? QStringLiteral("+") : QStringLiteral("-"));
                     ids = edit.Operation(QStringLiteral("moving"),
                                          objects,
                                          {{AttrLength, opening},
                                           {AttrAngle, away},
                                           {AttrRotationAngle, QStringLiteral("0")},
                                           {AttrCenter, QStringLiteral("0")}});
                 }
                 paths += VContourEdit::Mapped(secondPaths, ids);

                 VContourItems first = parts.first;
                 VContourItems second = VContourEdit::Mapped(parts.second, ids);
                 if (pivot)
                 {
                     first.last().after = VContourEdit::Seam(second.takeFirst(), false);
                 }
                 contour.CreatePiece(PieceName(values), first + second, paths);
                 if (values.Check(QStringLiteral("hide")))
                 {
                     contour.SetInLayout(false);
                 }
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::FoldSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr(
        "<b>Create</b>: zet aan de rand van A naar B een omslag (zoom of beleg). De zijkanten worden gespiegeld, "
        "zodat ze na het omvouwen passen. <b>Unfold</b>: vouwt het hele deel open over de rand van A naar B en "
        "maakt er een nieuw deel van.");
    spec.fields = {PieceField(),
                   Choice(QStringLiteral("way"), tr("Actie"), {QStringLiteral("Create"), QStringLiteral("Unfold")}),
                   NodeField(QStringLiteral("a"), tr("Vouwlijn: punt A")),
                   NodeField(QStringLiteral("b"), tr("Vouwlijn: punt B")),
                   FormulaField(QStringLiteral("depth"), tr("Create: diepte van de omslag"), QStringLiteral("4")),
                   NameField(tr("Opengevouwen deel")),
                   OriginalField()};
    spec.apply = [this](const Values &values) -> QString
    {
        const bool create = values.Choice(QStringLiteral("way")) == 0;
        if (create)
        {
            RequirePositive(values, QStringLiteral("depth"), tr("De diepte"));
        }
        else
        {
            PieceName(values);
        }
        Edit(create ? tr("vouw maken") : tr("openvouwen"),
             [this, &values, create](VPatternEdit &edit)
             {
                 edit.SetHelpers(true);
                 VContourEdit contour(edit, m_host.doc, m_host.data, values.Id(QStringLiteral("piece")));
                 int a = contour.IndexOf(values.Id(QStringLiteral("a")));
                 int b = contour.IndexOf(values.Id(QStringLiteral("b")));
                 if (a == b)
                 {
                     throw VException(tr("Kies twee verschillende punten van de contour."));
                 }
                 if (contour.Range(a, b).size() > contour.Range(b, a).size())
                 {
                     std::swap(a, b);
                 }
                 const quint32 pointA = contour.Items().at(a).object;
                 const quint32 pointB = contour.Items().at(b).object;
                 VContourItems rest = contour.Range(b, a);
                 // The fold line is not an edge any more. The sides run on with their own seam allowance.
                 const QString sideA = VContourEdit::Seam(rest.constLast(), true);
                 const QString sideB = VContourEdit::Seam(rest.constFirst(), false);
                 rest.last().after = sideA;
                 rest.first().before = sideB;

                 if (!create)
                 {
                     QVector<quint32> objects = VContourEdit::Objects(rest, contour.Paths());
                     objects.removeAll(pointA);
                     objects.removeAll(pointB);
                     const QHash<quint32, quint32> ids = edit.Operation(QStringLiteral("flippingByLine"),
                                                                        objects,
                                                                        {{AttrP1Line, QString::number(pointA)},
                                                                         {AttrP2Line, QString::number(pointB)}});
                     VContourItems mirrored = VContourEdit::Mapped(VContourEdit::Reversed(rest), ids);
                     mirrored.removeFirst();
                     mirrored.removeLast();
                     contour.CreatePiece(PieceName(values),
                                         rest + mirrored,
                                         contour.Paths() + VContourEdit::Mapped(contour.Paths(), ids)
                                             + QVector<VContourPath>{Line(tr("Vouwlijn"), {pointA, pointB})});
                     if (values.Check(QStringLiteral("hide")))
                     {
                         contour.SetInLayout(false);
                     }
                     return;
                 }

                 const QString axis = AngleVariable(edit, pointA, pointB);
                 const qreal axisAngle = QLineF(Position(pointA), Position(pointB)).angle();
                 const QPointF center = VContourEdit::Center(contour.Polygon(contour.Items()));
                 const int side = Normalized(QLineF(Position(pointA), center).angle() - axisAngle) >= 0 ? 1 : -1;
                 const QString depth = QStringLiteral("(%1)").arg(values.Formula(QStringLiteral("depth")));
                 const qreal depthValue = values.Number(QStringLiteral("depth"));
                 const QString twice = QStringLiteral("2*") + depth;
                 const quint32 corner1 = contour.FoldedPoint(a, false, axis, axisAngle, depth, depthValue, side, twice);
                 const quint32 corner2 = contour.FoldedPoint(b, true, axis, axisAngle, depth, depthValue, side, twice);

                 VContourPath fold;
                 fold.name = tr("Vouwlijn");
                 fold.items = contour.Range(a, b);
                 for (VContourItem &item : fold.items)
                 {
                     item.node = item.curve ? item.node : QDomElement();
                 }
                 VContourItems items = rest;
                 Notched(items);
                 VContourItem point1 = VContourEdit::NewPoint(corner1);
                 point1.before = sideA;
                 point1.after = currentSeamAllowance;
                 VContourItem point2 = VContourEdit::NewPoint(corner2);
                 point2.before = currentSeamAllowance;
                 point2.after = sideB;
                 items.append({point1, point2});
                 contour.ReplaceContour(items, {fold});
             });
        return {};
    };
    return spec;
}

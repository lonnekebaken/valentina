/************************************************************************
 **
 **  @file   vfunctionkeysgrading.cpp
 **  @date   January 2, 2027
 **
 **  @brief  Function keys F6 - F8: grading, sizes and measurements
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
#include <QFile>
#include <QLineF>
#include <QShortcut>
#include <QtMath>

#include "../ifc/ifcdef.h"
#include "../vgeometry/vabstractcurve.h"
#include "../vgeometry/vpointf.h"
#include "../vmisc/exception/vexception.h"
#include "../vmisc/vabstractvalapplication.h"
#include "../vpatterndb/vcontainer.h"
#include "../vpatterndb/vpiece.h"
#include "../vwidgets/vmaingraphicsscene.h"
#include "../xml/vpattern.h"
#include "vassemblydialogs.h"
#include "vpatternedit.h"

#include <QMainWindow>

namespace
{
const QString correspondenceName = QStringLiteral("#maatdelen"); // NOLINT

//---------------------------------------------------------------------------------------------------------------------
auto Choice(const QString &key, const QString &label, const QStringList &options, int value = 0) -> VFunctionField
{
    return {key, label, VFieldType::Choice, value, options, false};
}

//---------------------------------------------------------------------------------------------------------------------
auto TextField(const QString &key, const QString &label, const QString &value = QString()) -> VFunctionField
{
    return {key, label, VFieldType::Text, value, {}, true};
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief One line of text per size, with the difference from the size before. */
auto SizeTable(const QStringList &sizes, const QVector<qreal> &values, int base, const QString &unit) -> QString
{
    if (sizes.size() == 1)
    {
        return QStringLiteral("<b>%1 %2</b>").arg(values.constFirst(), 0, 'f', 2).arg(unit);
    }
    QString text = VFunctionKeys::tr("<table cellpadding='3'><tr><th>Maat</th><th>%1</th><th>Verschil met vorige</th>"
                                     "<th>Verschil met basis</th></tr>")
                       .arg(unit);
    for (int i = 0; i < sizes.size(); ++i)
    {
        text += QStringLiteral("<tr><td>%1</td><td align='right'>%2</td><td align='right'>%3</td><td "
                               "align='right'>%4</td></tr>")
                    .arg(i == base ? QStringLiteral("<b>%1</b>").arg(sizes.at(i).toHtmlEscaped())
                                   : sizes.at(i).toHtmlEscaped())
                    .arg(values.at(i), 0, 'f', 2)
                    .arg(i == 0 ? QString() : QString::number(values.at(i) - values.at(i - 1), 'f', 2))
                    .arg(values.at(i) - values.value(base), 0, 'f', 2);
    }
    return text + QStringLiteral("</table>");
}

//---------------------------------------------------------------------------------------------------------------------
void CheckSizeName(const QString &name, const QStringList &sizes)
{
    if (name.isEmpty() || name.contains(QChar(';')) || name.contains(QChar('|')) || name.contains(QChar('=')))
    {
        throw VException(VFunctionKeys::tr("Vul een naam voor de maat in, zonder ; | of =."));
    }
    if (sizes.contains(name))
    {
        throw VException(VFunctionKeys::tr("Maat %1 bestaat al.").arg(name));
    }
}
} // namespace

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreateF6()
{
    AddTab(tr("F6 Grading"));
    AddForm(QStringLiteral("Control"),
            tr("Opent de tabel waarin per maat de X- en Y-sprong voor een geselecteerd punt wordt ingevuld."),
            [this]() { return ControlSpec(); });
    AddForm(QStringLiteral("Copy Grading"),
            tr("Kopieert de gradatiesprongen van een bronpunt naar andere punten, in X en Y."),
            [this]() { return CopyGradingSpec(true, true); });
    AddForm(QStringLiteral("X Grading"),
            tr("Kopieert alleen de X-sprongen van een bronpunt naar andere punten."),
            [this]() { return CopyGradingSpec(true, false); });
    AddForm(QStringLiteral("Y Grading"),
            tr("Kopieert alleen de Y-sprongen van een bronpunt naar andere punten."),
            [this]() { return CopyGradingSpec(false, true); });
    AddForm(QStringLiteral("Proportional"),
            tr("Verdeelt de gradatie gelijkmatig tussen twee referentiepunten."),
            [this]() { return ProportionalSpec(); });
    AddForm(QStringLiteral("Report Grading"),
            tr("Neemt de gradatie over op een gedraaid of gespiegeld patroondeel, met de juiste richting."),
            [this]() { return ReportGradingSpec(); });
    AddForm(QStringLiteral("Orientation"),
            tr("Draait of spiegelt de gradatierichting (90° / Sym)."),
            [this]() { return GradeOrientationSpec(); });
    AddTool(QStringLiteral("Nest Visualization"),
            tr("Toont alle gegradeerde maten tegelijk over elkaar (F9), of verbergt ze weer (F10)."),
            [this]() { ShowNest(!m_showNest); });

    for (const bool show : {true, false})
    {
        auto *shortcut = new QShortcut(QKeySequence(show ? Qt::Key_F9 : Qt::Key_F10), m_host.window);
        connect(shortcut, &QShortcut::activated, this, [this, show]() { ShowNest(show); });
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ControlSpec() -> VFunctionSpec
{
    const VEvolution evolution = RequireEvolution();
    VFunctionSpec spec;
    spec.help = tr(
        "De sprong is de verplaatsing ten opzichte van de vorige maat: X naar rechts, Y omhoog. De tabel toont ook "
        "de groei die een punt al door zijn constructie heeft.");
    spec.fields = {PointField(QStringLiteral("point"), tr("Punt")),
                   {QStringLiteral("table"), QString(), VFieldType::Table, {}, {}, false}};
    for (int i = 0; i < evolution.sizes.size(); ++i)
    {
        spec.tableRows.append(i == evolution.base ? tr("%1 (basis)").arg(evolution.sizes.at(i)) : evolution.sizes.at(i));
    }
    spec.tableColumns = {tr("X-sprong"), tr("Y-sprong")};
    spec.tableSource = QStringLiteral("point");
    spec.loadTable = [this](const Values &values) -> QVector<QVector<qreal>>
    {
        const VEvolution current = Evolution();
        const quint32 point = values.OptionalId(QStringLiteral("point"));
        QVector<QVector<qreal>> table(current.sizes.size(), {0, 0});
        if (point == NULL_ID || !current.IsValid())
        {
            return table;
        }
        const QVector<QPointF> growth = MeasureGrowth({point}).value(point);
        for (int i = 1; i < growth.size(); ++i)
        {
            table[i] = {growth.at(i).x() - growth.at(i - 1).x(), growth.at(i).y() - growth.at(i - 1).y()};
        }
        return table;
    };
    spec.apply = [this, count = evolution.sizes.size()](const Values &values) -> QString
    {
        const VEvolution current = RequireEvolution();
        if (current.sizes.size() != count)
        {
            throw VException(tr("De maattabel is veranderd. Open Control opnieuw."));
        }
        const quint32 point = values.Id(QStringLiteral("point"));
        const QVector<QVector<qreal>> table = values.Table(QStringLiteral("table"));
        QVector<qreal> x;
        QVector<qreal> y;
        for (const QVector<qreal> &row : table)
        {
            x.append(row.at(0));
            y.append(row.at(1));
        }
        x = VEvolution::JumpsToAbsolute(x, current.base);
        y = VEvolution::JumpsToAbsolute(y, current.base);
        QVector<QPointF> growth;
        for (int i = 0; i < x.size(); ++i)
        {
            growth.append(QPointF(x.at(i), y.at(i)));
        }
        Edit(tr("gradatie"), [this, point, &growth](VPatternEdit &edit) { SetGrowth(edit, Growth{{point, growth}}); });
        return tr("Gradatie opgeslagen. Druk op F9 om alle maten te zien.");
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::CopyGradingSpec(bool x, bool y) -> VFunctionSpec
{
    RequireEvolution();
    VFunctionSpec spec;
    spec.fields = {PointField(QStringLiteral("source"), tr("Bronpunt")),
                   {QStringLiteral("objects"), tr("Kopiëren naar"), VFieldType::Objects, {}, {}, false}};
    spec.apply = [this, x, y](const Values &values) -> QString
    {
        const quint32 source = values.Id(QStringLiteral("source"));
        Edit(tr("gradatie kopiëren"),
             [this, &values, source, x, y](VPatternEdit &edit)
             {
                 QVector<quint32> points = PointsOf(edit, Selection(edit, values));
                 points.removeAll(source);
                 const Growth growth = MeasureGrowth(points + QVector<quint32>{source});
                 Growth targets;
                 for (const quint32 id : std::as_const(points))
                 {
                     QVector<QPointF> wanted = growth.value(id);
                     for (int i = 0; i < wanted.size(); ++i)
                     {
                         const QPointF from = growth.value(source).at(i);
                         wanted[i] = QPointF(x ? from.x() : wanted.at(i).x(), y ? from.y() : wanted.at(i).y());
                     }
                     targets.insert(id, wanted);
                 }
                 targets.insert(source, growth.value(source));
                 SetGrowth(edit, targets);
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ProportionalSpec() -> VFunctionSpec
{
    RequireEvolution();
    VFunctionSpec spec;
    spec.fields = {PointField(QStringLiteral("p1"), tr("Referentiepunt 1")),
                   PointField(QStringLiteral("p2"), tr("Referentiepunt 2")),
                   {QStringLiteral("objects"), tr("Tussenpunten"), VFieldType::Objects, {}, {}, false}};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 p1 = values.Id(QStringLiteral("p1"));
        const quint32 p2 = values.Id(QStringLiteral("p2"));
        const QPointF axis = Position(p2) - Position(p1);
        const qreal square = QPointF::dotProduct(axis, axis);
        if (p1 == p2 || qFuzzyIsNull(square))
        {
            throw VException(tr("Kies twee referentiepunten op verschillende plaatsen."));
        }
        Edit(tr("gradatie verdelen"),
             [this, &values, p1, p2, axis, square](VPatternEdit &edit)
             {
                 QVector<quint32> points = PointsOf(edit, Selection(edit, values));
                 points.removeAll(p1);
                 points.removeAll(p2);
                 if (points.isEmpty())
                 {
                     throw VException(tr("Kies minstens één punt tussen de referentiepunten."));
                 }
                 const Growth growth = MeasureGrowth({p1, p2});
                 Growth targets = growth;
                 for (const quint32 id : std::as_const(points))
                 {
                     const qreal part = qBound(0.0,
                                               QPointF::dotProduct(Position(id) - Position(p1), axis) / square,
                                               1.0);
                     QVector<QPointF> wanted;
                     for (int i = 0; i < growth.value(p1).size(); ++i)
                     {
                         wanted.append(growth.value(p1).at(i) * (1 - part) + growth.value(p2).at(i) * part);
                     }
                     targets.insert(id, wanted);
                 }
                 SetGrowth(edit, targets);
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ReportGradingSpec() -> VFunctionSpec
{
    RequireEvolution();
    VFunctionSpec spec;
    spec.help = tr(
        "Kies van het brondeel en het doeldeel dezelfde richting (van punt 1 naar punt 2). De draaiing volgt "
        "daaruit. Kies daarna het bronpunt en het doelpunt. Herhaal dat voor de andere punten.");
    spec.fields = {PointField(QStringLiteral("s1"), tr("Bron: richting punt 1")),
                   PointField(QStringLiteral("s2"), tr("Bron: richting punt 2")),
                   PointField(QStringLiteral("t1"), tr("Doel: richting punt 1")),
                   PointField(QStringLiteral("t2"), tr("Doel: richting punt 2")),
                   PointField(QStringLiteral("source"), tr("Bronpunt")),
                   PointField(QStringLiteral("target"), tr("Doelpunt")),
                   {QStringLiteral("mirror"), tr("Het doeldeel is gespiegeld"), VFieldType::Check, false, {}, false}};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 source = values.Id(QStringLiteral("source"));
        const quint32 target = values.Id(QStringLiteral("target"));
        const QLineF from(Position(values.Id(QStringLiteral("s1"))), Position(values.Id(QStringLiteral("s2"))));
        const QLineF to(Position(values.Id(QStringLiteral("t1"))), Position(values.Id(QStringLiteral("t2"))));
        if (source == target || qFuzzyIsNull(from.length()) || qFuzzyIsNull(to.length()))
        {
            throw VException(tr("Kies verschillende punten."));
        }
        const bool mirror = values.Check(QStringLiteral("mirror"));
        // A mirror image in the y axis turns the angle a into 180 - a.
        const qreal angle = to.angle() - (mirror ? 180 - from.angle() : from.angle());
        Edit(tr("gradatie overnemen"),
             [this, source, target, angle, mirror](VPatternEdit &edit)
             {
                 QVector<QPointF> growth = MeasureGrowth({source}).value(source);
                 for (QPointF &jump : growth)
                 {
                     jump = VEvolution::Transform(jump, angle, mirror, false);
                 }
                 SetGrowth(edit, Growth{{target, growth}});
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::GradeOrientationSpec() -> VFunctionSpec
{
    RequireEvolution();
    VFunctionSpec spec;
    spec.fields = {ObjectsField(),
                   Choice(QStringLiteral("way"),
                          tr("Richting"),
                          {tr("90° naar links"),
                           tr("90° naar rechts"),
                           tr("180°"),
                           tr("Sym X (links en rechts wisselen)"),
                           tr("Sym Y (boven en onder wisselen)")})};
    spec.apply = [this](const Values &values) -> QString
    {
        const int way = values.Choice(QStringLiteral("way"));
        const qreal angles[] = {90, -90, 180, 0, 0}; // NOLINT
        Edit(tr("gradatierichting"),
             [this, &values, way, angle = angles[way]](VPatternEdit &edit)
             {
                 Growth growth = MeasureGrowth(PointsOf(edit, Selection(edit, values)));
                 for (auto &jumps : growth)
                 {
                     for (QPointF &jump : jumps)
                     {
                         jump = VEvolution::Transform(jump, angle, way == 3, way == 4);
                     }
                 }
                 SetGrowth(edit, growth);
             });
        return {};
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreateF7()
{
    AddTab(tr("F7 Evolution System"));
    AddForm(QStringLiteral("Imp. EVT"),
            tr("Importeert een maattabel (.evt of .txt), bijvoorbeeld XS - XXL of 34 - 46."),
            [this]() { return ImportSizesSpec(); });
    AddForm(QStringLiteral("Basic Size"),
            tr("Stelt de basismaat van het patroon in."),
            [this]() { return BasicSizeSpec(); });
    AddForm(QStringLiteral("Add / Delete Size"),
            tr("Voegt extra maten toe aan de maattabel of verwijdert ze."),
            [this]() { return ChangeSizesSpec(); });
    AddTool(QStringLiteral("Size Correspondence"),
            tr("Bepaalt welke maat van welk patroondeel gebruikmaakt."),
            [this]() { EditCorrespondence(); });
    AddForm(QStringLiteral("Shrinkage"),
            tr("Verwerkt het krimp- of rekpercentage van de stof in lengte en breedte."),
            [this]() { return ShrinkageSpec(); });
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ImportSizesSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr(
        "Kies een bestand, of vul de maten zelf in. In een bestand staan de maten onder of naast elkaar. Een * bij "
        "een maat is de basismaat.");
    spec.fields = {{QStringLiteral("file"),
                    tr("Bestand"),
                    VFieldType::File,
                    {},
                    {tr("Maattabellen (*.evt *.EVT *.txt *.TXT)"), tr("Alle bestanden (*)")},
                    true},
                   TextField(QStringLiteral("sizes"), tr("Of maten"), QStringLiteral("XS S *M L XL XXL")),
                   TextField(QStringLiteral("base"), tr("Basismaat"))};
    spec.apply = [this](const Values &values) -> QString
    {
        QString content = values.Text(QStringLiteral("sizes"));
        if (const QString fileName = values.Text(QStringLiteral("file")); !fileName.isEmpty())
        {
            QFile file(fileName);
            if (!file.open(QIODevice::ReadOnly))
            {
                throw VException(tr("Het bestand kan niet geopend worden: %1").arg(file.errorString()));
            }
            const QByteArray data = file.read(1024 * 1024);
            if (data.contains('\0'))
            {
                throw VException(tr("Dit is geen tekstbestand. Exporteer de maattabel als tekst."));
            }
            content = QString::fromUtf8(data);
        }

        VEvolution evolution = VEvolution::FromFile(content);
        if (const QString base = values.Text(QStringLiteral("base")).trimmed(); !base.isEmpty())
        {
            evolution.base = static_cast<int>(evolution.sizes.indexOf(base));
            if (evolution.base < 0)
            {
                throw VException(tr("Maat %1 staat niet in de maattabel.").arg(base));
            }
        }
        if (evolution.sizes.size() < 2 || evolution.sizes.size() > 50)
        {
            throw VException(tr("Een maattabel heeft 2 tot 50 maten. Gevonden: %1.").arg(evolution.sizes.size()));
        }
        for (const QString &size : std::as_const(evolution.sizes))
        {
            CheckSizeName(size, {});
        }

        Edit(tr("maattabel importeren"),
             [this, &evolution](VPatternEdit &edit)
             {
                 const QStringList oldSizes = Evolution().sizes;
                 ReplaceEvolution(edit,
                                  evolution,
                                  [&evolution, &oldSizes](const QVector<qreal> &old) -> QVector<qreal>
                                  {
                                      QVector<qreal> result;
                                      for (int i = 0; i < evolution.sizes.size(); ++i)
                                      {
                                          // Same number of sizes: new names for the same range.
                                          const auto index = oldSizes.size() == evolution.sizes.size()
                                                                 ? i
                                                                 : oldSizes.indexOf(evolution.sizes.at(i));
                                          result.append(old.value(index));
                                      }
                                      return result;
                                  });
             });
        return tr("Maten: %1. Basismaat: %2.")
            .arg(evolution.sizes.join(QStringLiteral(", ")), evolution.sizes.at(evolution.base));
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::BasicSizeSpec() -> VFunctionSpec
{
    const VEvolution evolution = RequireEvolution();
    VFunctionSpec spec;
    spec.help = tr("De vorm van de maten verandert niet. De gradatie wordt voortaan vanaf deze maat getoond.");
    spec.fields = {Choice(QStringLiteral("size"), tr("Basismaat"), evolution.sizes, evolution.base)};
    spec.apply = [this](const Values &values) -> QString
    {
        VEvolution current = RequireEvolution();
        current.base = qMin(values.Choice(QStringLiteral("size")), static_cast<int>(current.sizes.size()) - 1);
        Edit(tr("basismaat"), [this, &current](VPatternEdit &edit) { ReplaceEvolution(edit, current, {}); });
        return tr("Basismaat is nu %1.").arg(current.sizes.at(current.base));
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ChangeSizesSpec() -> VFunctionSpec
{
    const VEvolution evolution = RequireEvolution();
    VFunctionSpec spec;
    spec.help = tr(
        "Een nieuwe maat krijgt een gradatie die in de reeks past: ertussenin, of één sprong verder aan het eind.");
    spec.fields = {Choice(QStringLiteral("way"), tr("Actie"), {tr("Toevoegen"), tr("Verwijderen")}),
                   TextField(QStringLiteral("name"), tr("Nieuwe maat")),
                   Choice(QStringLiteral("place"), tr("Plaats"), {tr("na"), tr("voor")}),
                   TextField(QStringLiteral("size"), tr("Bestaande maat"), evolution.sizes.constLast())};
    spec.apply = [this](const Values &values) -> QString
    {
        VEvolution current = RequireEvolution();
        const QString size = values.Text(QStringLiteral("size")).trimmed();
        const int index = static_cast<int>(current.sizes.indexOf(size));
        if (index < 0)
        {
            throw VException(tr("Maat %1 staat niet in de maattabel.").arg(size));
        }

        if (values.Choice(QStringLiteral("way")) == 0)
        {
            const QString name = values.Text(QStringLiteral("name")).trimmed();
            CheckSizeName(name, current.sizes);
            const int place = values.Choice(QStringLiteral("place")) == 0 ? index + 1 : index;
            current.sizes.insert(place, name);
            current.base += place <= current.base ? 1 : 0;
            Edit(tr("maat toevoegen"),
                 [this, &current, place](VPatternEdit &edit)
                 {
                     ReplaceEvolution(edit,
                                      current,
                                      [place](const QVector<qreal> &old) -> QVector<qreal>
                                      {
                                          QVector<qreal> result = old;
                                          result.insert(place, VEvolution::InsertedValue(old, place));
                                          return result;
                                      });
                 });
        }
        else
        {
            if (index == current.base)
            {
                throw VException(tr("De basismaat is niet te verwijderen. Kies eerst een andere basismaat."));
            }
            if (current.sizes.size() <= 2)
            {
                throw VException(tr("Een maattabel heeft minstens twee maten."));
            }
            current.sizes.removeAt(index);
            current.base -= index < current.base ? 1 : 0;
            Edit(tr("maat verwijderen"),
                 [this, &current, index](VPatternEdit &edit)
                 {
                     ReplaceEvolution(edit,
                                      current,
                                      [index](const QVector<qreal> &old) -> QVector<qreal>
                                      {
                                          QVector<qreal> result = old;
                                          result.removeAt(index);
                                          return result;
                                      });
                 });
        }
        return tr("Maten: %1").arg(current.sizes.join(QStringLiteral(", ")));
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::EditCorrespondence()
{
    const VEvolution evolution = RequireEvolution();
    QVector<QPair<quint32, QString>> pieces;
    const QHash<quint32, VPiece> *all = m_host.data->DataPieces();
    for (auto i = all->cbegin(); i != all->cend(); ++i)
    {
        pieces.append({i.key(), i.value().GetName()});
    }
    if (pieces.isEmpty())
    {
        throw VException(tr("Er zijn nog geen patroondelen. Maak ze eerst met F4 - Piece Extraction."));
    }
    std::sort(pieces.begin(), pieces.end());

    if (!m_dialog.isNull())
    {
        m_dialog->close();
    }
    VCorrespondenceDialog dialog(evolution.sizes, Correspondence(), pieces, m_host.window);
    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const QHash<quint32, QStringList> result = dialog.Result();
    Edit(tr("delen per maat"),
         [this, &result](VPatternEdit &edit)
         {
             // A piece without a limit has to come back in the layout.
             const QHash<quint32, QStringList> old = Correspondence();
             QStringList items{QStringLiteral("Delen per maat")};
             for (auto i = result.cbegin(); i != result.cend(); ++i)
             {
                 items.append(QStringLiteral("%1=%2").arg(i.key()).arg(i.value().join(QChar(';'))));
             }
             const QDomNodeList details = m_host.doc->elementsByTagName(QStringLiteral("detail"));
             for (int i = 0; i < details.size(); ++i)
             {
                 QDomElement detail = details.at(i).toElement();
                 const quint32 id = detail.attribute(VDomDocument::AttrId).toUInt();
                 if (old.contains(id) && !result.contains(id))
                 {
                     detail.setAttribute(QStringLiteral("inLayout"), trueStr);
                 }
             }
             result.isEmpty() ? edit.RemoveIncrement(correspondenceName)
                              : edit.SetIncrement(correspondenceName, QStringLiteral("0"), items.join(QChar('|')));
             ApplyCorrespondence();
         });
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ShrinkageSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.details = true;
    spec.help = tr(
        "Maakt een nieuw deel dat groter of kleiner is, zodat het na krimpen of rekken de juiste maat heeft. Krimpt "
        "de stof 3%, vul dan 3 in. Rekt de stof 3%, vul dan -3 in. Lengte is verticaal, breedte is horizontaal.");
    spec.fields = {
        PieceField(),
        {QStringLiteral("length"), tr("Krimp in lengte (%)"), VFieldType::PlainFormula, QStringLiteral("3"), {}, false},
        {QStringLiteral("width"), tr("Krimp in breedte (%)"), VFieldType::PlainFormula, QStringLiteral("2"), {}, false},
        NameField(tr("Deel met krimp")),
        OriginalField()};
    spec.apply = [this](const Values &values) -> QString
    {
        for (const QString &key : {QStringLiteral("length"), QStringLiteral("width")})
        {
            if (const qreal value = values.Number(key); value < -100 || value > 50)
            {
                throw VException(tr("Het percentage moet tussen -100 (rek) en 50 (krimp) liggen."));
            }
        }
        if (values.Text(QStringLiteral("name")).trimmed().isEmpty())
        {
            throw VException(tr("Geef het nieuwe patroondeel een naam."));
        }
        Edit(tr("krimp"), [this, &values](VPatternEdit &edit) { ShrinkPiece(edit, values); });
        return tr("Het nieuwe deel volgt de tekening en de maten.");
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::ShrinkPiece(VPatternEdit &edit, const Values &values)
{
    edit.SetHelpers(true);
    VContourEdit contour(edit, m_host.doc, m_host.data, values.Id(QStringLiteral("piece")));
    const QString factorX = QStringLiteral("(1/(1-(%1)/100))").arg(values.Formula(QStringLiteral("width")));
    const QString factorY = QStringLiteral("(1/(1-(%1)/100))").arg(values.Formula(QStringLiteral("length")));
    const quint32 origin = edit.BasePoint();

    QHash<quint32, quint32> points{{origin, origin}};
    const auto Vector = [&factorX, &factorY](const QString &length, const QString &angle) -> QPair<QString, QString>
    {
        return {QStringLiteral("%1*cosD(%2)*%3").arg(length, angle, factorX),
                QStringLiteral("%1*sinD(%2)*%3").arg(length, angle, factorY)};
    };
    const auto Scaled = [&](quint32 point) -> quint32
    {
        if (!points.contains(point))
        {
            const QString line = LineVariable(edit, origin, point);
            const auto vector = Vector(line, QStringLiteral("Angle") + line);
            points.insert(point, edit.Offset(origin, vector.first, vector.second));
        }
        return points.value(point);
    };

    QHash<quint32, quint32> curves;
    const auto ScaledCurve = [&](quint32 curve) -> quint32
    {
        if (curves.contains(curve))
        {
            return curves.value(curve);
        }

        QVector<VSplineNode> nodes = CurveNodes(edit, curve);
        if (!nodes.isEmpty())
        {
            // The control points of a Bezier curve scale along with the curve.
            for (int i = 0; i < nodes.size(); ++i)
            {
                VSplineNode &node = nodes[i];
                node.point = Scaled(node.point);
                const auto Handle = [&Vector](QString &angle, QString &length)
                {
                    const auto vector = Vector(length, angle);
                    angle = VPatternEdit::OffsetAngle(vector.first, vector.second);
                    length = VPatternEdit::OffsetLength(vector.first, vector.second);
                };
                if (i > 0)
                {
                    Handle(node.angle1, node.length1);
                }
                if (i + 1 < nodes.size())
                {
                    Handle(node.angle2, node.length2);
                }
            }
            nodes.first().angle1 = QStringLiteral("%1 + 180").arg(nodes.constFirst().angle2);
            nodes.last().angle2 = QStringLiteral("%1 + 180").arg(nodes.constLast().angle1);
        }
        else
        {
            // An arc is not an arc any more after scaling. Lay a smooth curve through points of it.
            const int parts = 8;
            QVector<quint32> through;
            for (int i = 0; i <= parts; ++i)
            {
                through.append(
                    Scaled(edit.CutCurve(curve, QStringLiteral("%1*%2/%3").arg(Name(curve)).arg(i).arg(parts))));
            }
            for (int i = 0; i <= parts; ++i)
            {
                VSplineNode node;
                node.point = through.at(i);
                const quint32 before = through.at(qMax(0, i - 1));
                const quint32 after = through.at(qMin(parts, i + 1));
                const QString line = LineVariable(edit, before, after);
                node.angle2 = QStringLiteral("Angle") + line;
                node.angle1 = node.angle2 + QStringLiteral(" + 180");
                node.length1 = line + (i == 0 || i == parts ? QStringLiteral("/3") : QStringLiteral("/6"));
                node.length2 = node.length1;
                nodes.append(node);
            }
        }
        curves.insert(curve, edit.SplinePath(nodes));
        return curves.value(curve);
    };

    const auto ScaledItems = [&](const VContourItems &items) -> VContourItems
    {
        VContourItems result;
        for (const VContourItem &item : items)
        {
            if (!item.curve)
            {
                result.append(item.With(Scaled(item.object)));
                continue;
            }
            // The new curve can have another type than the old one.
            const quint32 curve = ScaledCurve(item.object);
            const bool simple = edit.Find(curve).attribute(AttrType) == QLatin1String("simpleInteractive");
            VContourItem copy = item.With(curve);
            copy.modelType = simple ? QStringLiteral("modelingSpline") : QStringLiteral("modelingPath");
            result.append(copy);
        }
        return result;
    };

    const VContourItems items = ScaledItems(contour.Items());
    QVector<VContourPath> paths = contour.Paths();
    for (VContourPath &path : paths)
    {
        path.items = ScaledItems(path.items);
    }
    contour.CreatePiece(values.Text(QStringLiteral("name")).trimmed(), items, paths);
    if (values.Check(QStringLiteral("hide")))
    {
        contour.SetInLayout(false);
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::CreateF8()
{
    AddTab(tr("F8 Measurement & Assembly").replace(QChar('&'), QStringLiteral("&&")));
    AddForm(QStringLiteral("Length Measure"),
            tr("Meet de lengte van een lijn of curve en het verschil tussen de maten."),
            [this]() { return LengthSpec(); });

    const auto Walker = [this]() -> VSizeWalker
    { return [this](const VSizeVisitor &visitor) { return WalkSizes(visitor); }; };
    for (const bool compare : {false, true})
    {
        AddTool(compare ? QStringLiteral("Spreadsheet") : QStringLiteral("Seam Length"),
                compare
                    ? tr("Opent een meettabel om gemeten naden naast elkaar te vergelijken, zoals armsgat en mouwkop.")
                    : tr("Berekent de som van meerdere naadlijnen."),
                [this, compare, Walker]()
                {
                    m_host.prepare(true);
                    auto *dialog
                        = new VSeamTableDialog(compare, m_host.doc, m_host.data, Walker(), BaseSize(), m_host.window);
                    connect(m_host.sceneDetails,
                            &VMainGraphicsScene::ChoosedObject,
                            dialog,
                            &VSeamTableDialog::ObjectChosen);
                    ShowDialog(dialog);
                });
    }

    AddForm(QStringLiteral("Angle / Area"),
            tr("Meet de hoek tussen twee lijnen, of de oppervlakte van een patroondeel."),
            [this]() { return AngleAreaSpec(); });
    for (const bool walk : {false, true})
    {
        AddTool(walk ? QStringLiteral("Walk Pieces (Pivot)") : QStringLiteral("Marry / Assemble"),
                walk ? tr("Laat een deel langs de naadlijn van een ander deel rollen, om knipjes en naadlengtes te "
                          "controleren.")
                     : tr("Legt twee patroondelen tijdelijk tegen elkaar om de overgang te controleren."),
                [this, walk]()
                {
                    m_host.prepare(true);
                    ShowDialog(new VAssembleDialog(walk, m_host.doc, m_host.data, m_host.window));
                });
    }
    AddTool(QStringLiteral("Variant"),
            tr("Toont de lijst met alle patroondelen, aantallen en stofsoorten voor productie."),
            [this]()
            {
                if (!m_dialog.isNull())
                {
                    m_dialog->close();
                }
                VVariantDialog dialog(m_host.doc, m_host.data, m_host.window);
                dialog.exec();
            });
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::LengthSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.help = tr(
        "Kies twee punten voor een rechte lijn, of een curve. Met maten in het patroon ziet u de lengte per maat.");
    spec.fields = {PointField(QStringLiteral("p1"), tr("Eerste punt"), true),
                   PointField(QStringLiteral("p2"), tr("Tweede punt"), true),
                   {QStringLiteral("curve"), tr("Of een curve"), VFieldType::Curve, {}, {}, true}};
    spec.apply = [this](const Values &values) -> QString
    {
        const quint32 curve = values.OptionalId(QStringLiteral("curve"));
        const quint32 p1 = curve == NULL_ID ? values.Id(QStringLiteral("p1")) : NULL_ID;
        const quint32 p2 = curve == NULL_ID ? values.Id(QStringLiteral("p2")) : NULL_ID;
        QVector<qreal> lengths;
        const QStringList sizes = WalkSizes(
            [this, curve, p1, p2, &lengths](int)
            {
                lengths.append(ToUnit(curve == NULL_ID
                                          ? QLineF(Position(p1), Position(p2)).length()
                                          : m_host.data->GeometricObject<VAbstractCurve>(curve)->GetLength()));
            });
        return SizeTable(sizes, lengths, BaseSize(), UnitsToStr(*m_host.data->GetPatternUnit(), true));
    };
    return spec;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::AngleAreaSpec() -> VFunctionSpec
{
    VFunctionSpec spec;
    spec.fields = {Choice(QStringLiteral("what"),
                          tr("Meten"),
                          {tr("Hoek tussen twee lijnen"), tr("Oppervlakte van een patroondeel")}),
                   PointField(QStringLiteral("a1"), tr("Lijn 1: van"), true),
                   PointField(QStringLiteral("a2"), tr("Lijn 1: tot"), true),
                   PointField(QStringLiteral("b1"), tr("Lijn 2: van"), true),
                   PointField(QStringLiteral("b2"), tr("Lijn 2: tot"), true),
                   {QStringLiteral("piece"), tr("Patroondeel"), VFieldType::Piece, {}, {}, true}};
    spec.apply = [this](const Values &values) -> QString
    {
        QVector<qreal> results;
        if (values.Choice(QStringLiteral("what")) == 0)
        {
            const quint32 a1 = values.Id(QStringLiteral("a1"));
            const quint32 a2 = values.Id(QStringLiteral("a2"));
            const quint32 b1 = values.Id(QStringLiteral("b1"));
            const quint32 b2 = values.Id(QStringLiteral("b2"));
            const QStringList sizes = WalkSizes(
                [this, a1, a2, b1, b2, &results](int)
                {
                    const qreal angle = QLineF(Position(a1), Position(a2)).angleTo(QLineF(Position(b1), Position(b2)));
                    results.append(angle > 180 ? 360 - angle : angle);
                });
            return SizeTable(sizes, results, BaseSize(), tr("graden"));
        }

        const quint32 id = values.Id(QStringLiteral("piece"));
        const auto SquareCm = [](const QVector<QPointF> &points) -> qreal
        {
            qreal area = 0;
            for (int i = 0; i < points.size(); ++i)
            {
                const QPointF &p1 = points.at(i);
                const QPointF &p2 = points.at((i + 1) % points.size());
                area += p1.x() * p2.y() - p2.x() * p1.y();
            }
            const qreal cm = ToPixel(1, Unit::Cm);
            return qAbs(area) / 2 / (cm * cm);
        };
        QVector<qreal> cutting;
        const QStringList sizes = WalkSizes(
            [this, id, &results, &cutting, SquareCm](int)
            {
                const VPiece piece = m_host.data->GetPiece(id);
                QVector<QPointF> seam;
                const QVector<VLayoutPoint> points = piece.FullMainPathPoints(m_host.data);
                for (const VLayoutPoint &point : points)
                {
                    seam.append(point);
                }
                results.append(SquareCm(seam));
                QVector<QPointF> cut;
                const QVector<VLayoutPoint> cutPoints = piece.IsSeamAllowance() && !piece.IsSeamAllowanceBuiltIn()
                                                            ? piece.FullSeamAllowancePoints(m_host.data)
                                                            : points;
                for (const VLayoutPoint &point : cutPoints)
                {
                    cut.append(point);
                }
                cutting.append(SquareCm(cut));
            });
        const int base = BaseSize();
        return tr("Zonder naad (%1 m²):").arg(results.value(base, results.constFirst()) / 10000, 0, 'f', 4)
               + SizeTable(sizes, results, base, QStringLiteral("cm²"))
               + tr("Met naad (%1 m²):").arg(cutting.value(base, cutting.constFirst()) / 10000, 0, 'f', 4)
               + SizeTable(sizes, cutting, base, QStringLiteral("cm²"));
    };
    return spec;
}

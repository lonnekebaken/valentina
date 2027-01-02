/************************************************************************
 **
 **  @file   vassemblydialogs.cpp
 **  @date   January 2, 2027
 **
 **  @brief  Measurement, assembly and variant windows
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
#include "vassemblydialogs.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGraphicsPathItem>
#include <QGraphicsView>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSlider>
#include <QTableWidget>
#include <QTransform>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QtMath>

#include "../ifc/ifcdef.h"
#include "../vgeometry/vgobject.h"
#include "../vlayout/vlayoutpoint.h"
#include "../vmisc/exception/vexception.h"
#include "../vmisc/vabstractvalapplication.h"
#include "../vpatterndb/floatItemData/vpiecelabeldata.h"
#include "../vpatterndb/vcontainer.h"
#include "../vpatterndb/vpiece.h"
#include "../vpatterndb/vpiecenode.h"
#include "../vpatterndb/vpiecepath.h"
#include "../vtools/undocommands/savepieceoptions.h"
#include "../xml/vpattern.h"

namespace
{
//---------------------------------------------------------------------------------------------------------------------
auto Units(qreal pixels) -> qreal
{
    return VAbstractValApplication::VApp()->fromPixel(pixels);
}

//---------------------------------------------------------------------------------------------------------------------
auto Text(qreal value) -> QString
{
    return QString::number(value, 'f', 2);
}

//---------------------------------------------------------------------------------------------------------------------
auto ReadOnly(const QString &text) -> QTableWidgetItem *
{
    auto *item = new QTableWidgetItem(text);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
}

//---------------------------------------------------------------------------------------------------------------------
auto Buttons(QDialog *dialog, const QString &accept, const QString &name) -> QDialogButtonBox *
{
    auto *buttons = new QDialogButtonBox(dialog);
    if (!accept.isEmpty())
    {
        buttons->addButton(accept, QDialogButtonBox::AcceptRole)->setObjectName(name);
    }
    buttons->addButton(VVariantDialog::tr("Sluiten"), QDialogButtonBox::RejectRole)
        ->setObjectName(QStringLiteral("close"));
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    return buttons;
}
} // namespace

//---------------------------------------------------------------------------------------------------------------------
void ExportTable(const QTableWidget *table, const QString &name, QWidget *parent)
{
    const QString fileName = QFileDialog::getSaveFileName(parent,
                                                          VVariantDialog::tr("Opslaan als CSV"),
                                                          name + QStringLiteral(".csv"),
                                                          QStringLiteral("CSV (*.csv)"));
    if (fileName.isEmpty())
    {
        return;
    }

    const auto Cell = [](QString text) -> QString
    { return QChar('"') + text.replace(QChar('"'), QStringLiteral("\"\"")) + QChar('"'); };

    QStringList lines;
    QStringList header{Cell(QString())};
    for (int column = 0; column < table->columnCount(); ++column)
    {
        header.append(Cell(table->horizontalHeaderItem(column)->text()));
    }
    lines.append(header.join(QChar(';')));
    for (int row = 0; row < table->rowCount(); ++row)
    {
        const QTableWidgetItem *rowHeader = table->verticalHeaderItem(row);
        QStringList cells{Cell(rowHeader != nullptr ? rowHeader->text() : QString::number(row + 1))};
        for (int column = 0; column < table->columnCount(); ++column)
        {
            const QTableWidgetItem *item = table->item(row, column);
            QString text = item != nullptr ? item->text() : QString();
            if (item != nullptr && (item->flags() & Qt::ItemIsUserCheckable) != 0)
            {
                text = item->checkState() == Qt::Checked ? QStringLiteral("1") : QStringLiteral("0");
            }
            cells.append(Cell(text));
        }
        lines.append(cells.join(QChar(';')));
    }

    QSaveFile file(fileName);
    // The byte order mark makes Excel read the accents correctly.
    const QByteArray content = QByteArray("\xEF\xBB\xBF") + lines.join(QStringLiteral("\r\n")).toUtf8() + "\r\n";
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size() || !file.commit())
    {
        QMessageBox::warning(parent, VVariantDialog::tr("Opslaan als CSV"), file.errorString());
    }
}

//---------------------------------------------------------------------------------------------------------------------
auto VSeam::Points(const VContainer *data, quint32 piece, quint32 from, quint32 to, bool backwards) -> QVector<QPointF>
{
    const QVector<VPieceNode> nodes = data->GetPiece(piece).GetPath().GetNodes();
    const int first = VPiecePath::indexOfNode(nodes, backwards ? to : from);
    const int last = VPiecePath::indexOfNode(nodes, backwards ? from : to);
    if (first < 0 || last < 0)
    {
        return {};
    }

    VPiecePath path(PiecePathType::InternalPath);
    const int count = static_cast<int>(nodes.size());
    int i = first;
    do
    {
        path.Append(nodes.at(i));
        i = (i + 1) % count;
    } while (i != (last + 1) % count);

    QVector<QPointF> points;
    const QVector<VLayoutPoint> pathPoints = path.PathPoints(data);
    points.reserve(pathPoints.size());
    for (const VLayoutPoint &point : pathPoints)
    {
        points.append(point);
    }
    if (backwards)
    {
        std::reverse(points.begin(), points.end());
    }
    return points;
}

//---------------------------------------------------------------------------------------------------------------------
auto VSeam::Length(const QVector<QPointF> &points) -> qreal
{
    qreal length = 0;
    for (int i = 1; i < points.size(); ++i)
    {
        length += QLineF(points.at(i - 1), points.at(i)).length();
    }
    return length;
}

//---------------------------------------------------------------------------------------------------------------------
auto VSeam::At(const QVector<QPointF> &points, qreal distance) -> QLineF
{
    QLineF last;
    for (int i = 1; i < points.size(); ++i)
    {
        const QLineF line(points.at(i - 1), points.at(i));
        const qreal length = line.length();
        if (length < 1e-6)
        {
            continue;
        }
        if (distance <= length)
        {
            return QLineF(line.pointAt(distance / length), line.pointAt(distance / length + 1)).unitVector();
        }
        distance -= length;
        last = QLineF(line.p2(), line.pointAt(2)).unitVector();
    }
    return last;
}

//---------------------------------------------------------------------------------------------------------------------
void VSeam::FillPieces(QComboBox *combo, const VPattern *doc, const VContainer *data)
{
    const QSignalBlocker blocker(combo);
    combo->clear();
    const QVector<quint32> pieces = doc->GetActivePPPieces();
    for (const quint32 id : pieces)
    {
        if (data->DataPieces()->contains(id))
        {
            combo->addItem(data->GetPiece(id).GetName(), id);
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VSeam::FillNodes(QComboBox *combo, const VContainer *data, quint32 piece)
{
    const QSignalBlocker blocker(combo);
    combo->clear();
    if (!data->DataPieces()->contains(piece))
    {
        return;
    }
    const QVector<VPieceNode> nodes = data->GetPiece(piece).GetPath().GetNodes();
    for (const VPieceNode &node : nodes)
    {
        if (node.GetTypeTool() == Tool::NodePoint && !node.IsExcluded())
        {
            combo->addItem(data->GetGObject(node.GetId())->name(), node.GetId());
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
VSeamTableDialog::VSeamTableDialog(
    bool compare, VPattern *doc, const VContainer *data, VSizeWalker walker, int baseSize, QWidget *parent)
  : QDialog(parent),
    m_compare(compare),
    m_doc(doc),
    m_data(data),
    m_walker(std::move(walker)),
    m_baseSize(baseSize),
    m_piece(new QComboBox(this)),
    m_from(new QComboBox(this)),
    m_to(new QComboBox(this)),
    m_group(new QComboBox(this)),
    m_backwards(new QCheckBox(tr("andere kant om"), this)),
    m_table(new QTableWidget(this))
{
    setObjectName(QStringLiteral("VSeamTableDialog"));
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(compare ? tr("Spreadsheet - naden vergelijken") : tr("Seam Length - som van naadlijnen"));
    resize(760, 460);
    m_piece->setObjectName(QStringLiteral("piece"));
    m_from->setObjectName(QStringLiteral("from"));
    m_to->setObjectName(QStringLiteral("to"));
    m_group->setObjectName(QStringLiteral("group"));
    m_backwards->setObjectName(QStringLiteral("backwards"));
    m_table->setObjectName(QStringLiteral("table"));

    auto *layout = new QVBoxLayout(this);
    auto *help = new QLabel(compare ? tr("Voeg naden toe aan groep A (bijv. armsgat) en groep B (bijv. mouwkop). De "
                                         "tabel toont per maat de lengtes en het verschil.")
                                    : tr("Voeg de naden toe die bij elkaar opgeteld moeten worden. Klik op twee punten "
                                         "van een patroondeel, of kies ze hieronder."),
                            this);
    help->setWordWrap(true);
    layout->addWidget(help);

    auto *row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("Deel"), this));
    row->addWidget(m_piece, 1);
    row->addWidget(new QLabel(tr("van"), this));
    row->addWidget(m_from);
    row->addWidget(new QLabel(tr("tot"), this));
    row->addWidget(m_to);
    row->addWidget(m_backwards);
    m_group->addItems({tr("groep A"), tr("groep B")});
    m_group->setVisible(compare);
    row->addWidget(m_group);
    auto *add = new QPushButton(tr("Toevoegen"), this);
    add->setObjectName(QStringLiteral("add"));
    add->setAutoDefault(false);
    row->addWidget(add);
    layout->addLayout(row);
    layout->addWidget(m_table, 1);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *remove = buttons->addButton(tr("Rij verwijderen"), QDialogButtonBox::ActionRole);
    remove->setAutoDefault(false);
    QPushButton *csv = buttons->addButton(tr("CSV opslaan..."), QDialogButtonBox::ActionRole);
    csv->setAutoDefault(false);
    buttons->addButton(tr("Sluiten"), QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    layout->addWidget(buttons);

    VSeam::FillPieces(m_piece, doc, data);
    const auto FillNodes = [this]()
    {
        VSeam::FillNodes(m_from, m_data, m_piece->currentData().toUInt());
        VSeam::FillNodes(m_to, m_data, m_piece->currentData().toUInt());
        m_to->setCurrentIndex(qMin(1, m_to->count() - 1));
    };
    FillNodes();
    connect(m_piece, QOverload<int>::of(&QComboBox::currentIndexChanged), this, FillNodes);
    connect(add, &QPushButton::clicked, this, &VSeamTableDialog::AddSeam);
    connect(remove,
            &QPushButton::clicked,
            this,
            [this]()
            {
                if (const int current = m_table->currentRow(); current >= 0 && current < m_seams.size())
                {
                    m_seams.removeAt(current);
                    Calculate();
                }
            });
    connect(csv,
            &QPushButton::clicked,
            this,
            [this]() { ExportTable(m_table, m_compare ? tr("naadvergelijking") : tr("naadlengte"), this); });
}

//---------------------------------------------------------------------------------------------------------------------
void VSeamTableDialog::AddSeam()
{
    if (m_from->currentIndex() < 0 || m_to->currentIndex() < 0)
    {
        return;
    }
    Seam seam;
    seam.piece = m_piece->currentData().toUInt();
    seam.from = m_from->currentData().toUInt();
    seam.to = m_to->currentData().toUInt();
    seam.backwards = m_backwards->isChecked();
    seam.group = m_compare ? m_group->currentIndex() : 0;
    seam.name = QStringLiteral("%1: %2-%3").arg(m_piece->currentText(), m_from->currentText(), m_to->currentText());
    if (m_compare)
    {
        seam.name.prepend(seam.group == 0 ? QStringLiteral("A  ") : QStringLiteral("B  "));
    }
    m_seams.append(seam);
    Calculate();
}

//---------------------------------------------------------------------------------------------------------------------
void VSeamTableDialog::ObjectChosen(quint32 id, SceneObject type)
{
    if (type != SceneObject::Point)
    {
        return;
    }
    for (int i = 0; i < m_piece->count(); ++i)
    {
        const quint32 piece = m_piece->itemData(i).toUInt();
        if (!m_data->DataPieces()->contains(piece) || !m_data->GetPiece(piece).GetPath().Contains(id))
        {
            continue;
        }
        if (m_piece->currentIndex() != i)
        {
            m_piece->setCurrentIndex(i);
            m_pickTo = false;
        }
        QComboBox *combo = m_pickTo ? m_to : m_from;
        combo->setCurrentIndex(combo->findData(id));
        if (m_pickTo)
        {
            AddSeam();
        }
        m_pickTo = !m_pickTo;
        return;
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VSeamTableDialog::Calculate()
{
    // A piece can be gone after an undo.
    for (int i = static_cast<int>(m_seams.size()) - 1; i >= 0; --i)
    {
        if (!m_data->DataPieces()->contains(m_seams.at(i).piece))
        {
            m_seams.removeAt(i);
        }
    }

    QVector<QVector<qreal>> lengths; // [size][seam]
    const QStringList sizes = m_walker(
        [this, &lengths](int)
        {
            QVector<qreal> column;
            for (const Seam &seam : std::as_const(m_seams))
            {
                column.append(
                    Units(VSeam::Length(VSeam::Points(m_data, seam.piece, seam.from, seam.to, seam.backwards))));
            }
            lengths.append(column);
        });

    QStringList rows;
    for (const Seam &seam : std::as_const(m_seams))
    {
        rows.append(seam.name);
    }
    const int count = static_cast<int>(m_seams.size());
    rows.append(m_compare ? QStringList{tr("Totaal A"), tr("Totaal B"), tr("Verschil B - A")} : QStringList{tr("Som")});
    rows.append(tr("Verschil met basismaat"));

    m_table->clear();
    m_table->setRowCount(static_cast<int>(rows.size()));
    m_table->setColumnCount(static_cast<int>(sizes.size()));
    m_table->setVerticalHeaderLabels(rows);
    m_table->setHorizontalHeaderLabels(sizes);

    const auto Total = [this, &lengths](int size, int group) -> qreal
    {
        qreal total = 0;
        for (int i = 0; i < m_seams.size(); ++i)
        {
            total += m_seams.at(i).group == group ? lengths.at(size).at(i) : 0;
        }
        return total;
    };
    const int base = qBound(0, m_baseSize, static_cast<int>(sizes.size()) - 1);
    for (int size = 0; size < sizes.size() && size < lengths.size(); ++size)
    {
        for (int i = 0; i < count; ++i)
        {
            m_table->setItem(i, size, ReadOnly(Text(lengths.at(size).at(i))));
        }
        const qreal a = Total(size, 0);
        const qreal b = Total(size, 1);
        m_table->setItem(count, size, ReadOnly(Text(a)));
        if (m_compare)
        {
            m_table->setItem(count + 1, size, ReadOnly(Text(b)));
            m_table->setItem(count + 2, size, ReadOnly(Text(b - a)));
            m_table->setItem(count + 3, size, ReadOnly(Text(b - a - (Total(base, 1) - Total(base, 0)))));
        }
        else
        {
            m_table->setItem(count + 1, size, ReadOnly(Text(a - Total(base, 0))));
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
VAssembleDialog::VAssembleDialog(bool walk, VPattern *doc, const VContainer *data, QWidget *parent)
  : QDialog(parent),
    m_walk(walk),
    m_data(data),
    m_mirror(new QCheckBox(tr("Deel 2 spiegelen"), this)),
    m_slider(new QSlider(Qt::Horizontal, this)),
    m_info(new QLabel(this)),
    m_view(new QGraphicsView(this))
{
    setObjectName(QStringLiteral("VAssembleDialog"));
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(walk ? tr("Walk Pieces - deel langs de naad laten rollen") : tr("Marry - delen tegen elkaar"));
    resize(820, 680);

    auto *layout = new QVBoxLayout(this);
    auto *help
        = new QLabel(walk ? tr("Kies van beide delen de naad. Met de schuif rolt deel 2 langs de naad van deel 1. "
                               "Het patroon zelf verandert niet.")
                          : tr("Kies van beide delen de naad. Deel 2 wordt tegen deel 1 gelegd. Het patroon zelf "
                               "verandert niet."),
                     this);
    help->setWordWrap(true);
    layout->addWidget(help);

    auto *grid = new QGridLayout;
    for (int i = 0; i < 2; ++i)
    {
        Side &side = m_sides[i]; // NOLINT
        side = {new QComboBox(this),
                new QComboBox(this),
                new QComboBox(this),
                new QCheckBox(tr("andere kant om"), this)};
        const QString number = QString::number(i + 1);
        side.piece->setObjectName(QStringLiteral("piece") + number);
        side.from->setObjectName(QStringLiteral("from") + number);
        side.to->setObjectName(QStringLiteral("to") + number);
        side.backwards->setObjectName(QStringLiteral("backwards") + number);
        grid->addWidget(new QLabel(tr("Deel %1").arg(i + 1), this), i, 0);
        grid->addWidget(side.piece, i, 1);
        grid->addWidget(new QLabel(tr("naad van"), this), i, 2);
        grid->addWidget(side.from, i, 3);
        grid->addWidget(new QLabel(tr("tot"), this), i, 4);
        grid->addWidget(side.to, i, 5);
        grid->addWidget(side.backwards, i, 6);

        VSeam::FillPieces(side.piece, doc, data);
        side.piece->setCurrentIndex(qMin(i, side.piece->count() - 1));
        const auto FillNodes = [this, &side]()
        {
            VSeam::FillNodes(side.from, m_data, side.piece->currentData().toUInt());
            VSeam::FillNodes(side.to, m_data, side.piece->currentData().toUInt());
            side.to->setCurrentIndex(qMin(1, side.to->count() - 1));
        };
        FillNodes();
        connect(side.piece,
                QOverload<int>::of(&QComboBox::currentIndexChanged),
                this,
                [this, FillNodes]()
                {
                    FillNodes();
                    Update(true);
                });
        connect(side.from, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() { Update(true); });
        connect(side.to, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() { Update(true); });
        connect(side.backwards, &QCheckBox::toggled, this, [this]() { Update(true); });
    }
    grid->setColumnStretch(1, 1);
    layout->addLayout(grid);

    m_mirror->setObjectName(QStringLiteral("mirror"));
    connect(m_mirror, &QCheckBox::toggled, this, [this]() { Update(true); });
    layout->addWidget(m_mirror);

    m_slider->setObjectName(QStringLiteral("slider"));
    m_slider->setRange(0, 1000);
    m_slider->setVisible(walk);
    connect(m_slider, &QSlider::valueChanged, this, [this]() { Update(false); });
    layout->addWidget(m_slider);
    m_info->setObjectName(QStringLiteral("info"));
    layout->addWidget(m_info);

    m_view->setScene(new QGraphicsScene(m_view));
    m_view->setRenderHint(QPainter::Antialiasing);
    m_view->setDragMode(QGraphicsView::ScrollHandDrag);
    layout->addWidget(m_view, 1);
    layout->addWidget(Buttons(this, QString(), QString()));
}

//---------------------------------------------------------------------------------------------------------------------
void VAssembleDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    Update(true);
}

//---------------------------------------------------------------------------------------------------------------------
void VAssembleDialog::Update(bool fit)
{
    QGraphicsScene *scene = m_view->scene();
    scene->clear();

    QVector<QPointF> seams[2]; // NOLINT
    QPainterPath contours[2];  // NOLINT
    for (int i = 0; i < 2; ++i)
    {
        const Side &side = m_sides[i]; // NOLINT
        const quint32 piece = side.piece->currentData().toUInt();
        if (!m_data->DataPieces()->contains(piece) || side.from->currentIndex() < 0 || side.to->currentIndex() < 0)
        {
            m_info->setText(tr("Kies twee patroondelen."));
            return;
        }
        seams[i] = VSeam::Points(m_data,
                                 piece,
                                 side.from->currentData().toUInt(),
                                 side.to->currentData().toUInt(),
                                 side.backwards->isChecked());
        contours[i] = m_data->GetPiece(piece).MainPathPath(m_data);
        if (seams[i].size() < 2)
        {
            m_info->setText(tr("Kies twee verschillende punten."));
            return;
        }
    }

    const qreal length1 = VSeam::Length(seams[0]);
    const qreal length2 = VSeam::Length(seams[1]);
    const qreal distance = m_walk ? qMax(length1, length2) * m_slider->value() / 1000.0 : 0;
    const QLineF at1 = VSeam::At(seams[0], qMin(distance, length1));
    QLineF at2 = VSeam::At(seams[1], qMin(distance, length2));

    QTransform mirror;
    if (m_mirror->isChecked())
    {
        mirror.scale(-1, 1);
        at2 = mirror.map(at2);
    }

    // Lay the contact point and the direction of seam 2 on those of seam 1.
    QLineF direction1 = at1;
    QLineF direction2 = at2;
    if (!m_walk)
    {
        // Without walking the whole seam counts, not only its start.
        direction1 = QLineF(seams[0].constFirst(), seams[0].constLast());
        direction2 = mirror.map(QLineF(seams[1].constFirst(), seams[1].constLast()));
    }
    QTransform place;
    place.translate(at1.x1(), at1.y1());
    place.rotate(-(direction1.angle() - direction2.angle()));
    place.translate(-at2.x1(), -at2.y1());
    const QTransform transform = mirror * place;

    const auto SeamPath = [](const QVector<QPointF> &points) -> QPainterPath
    {
        QPainterPath path;
        path.addPolygon(QPolygonF(points));
        return path;
    };
    const auto Pen = [](const QColor &color, qreal width) -> QPen
    {
        QPen pen(color, width);
        pen.setCosmetic(true);
        return pen;
    };
    const QColor blue(20, 90, 170);
    const QColor orange(200, 90, 10);
    scene->addPath(contours[0], Pen(blue, 1.2), QColor(20, 90, 170, 30));
    scene->addPath(transform.map(contours[1]), Pen(orange, 1.2), QColor(200, 90, 10, 30));
    scene->addPath(SeamPath(seams[0]), Pen(blue, 3));
    scene->addPath(transform.map(SeamPath(seams[1])), Pen(orange, 3));
    if (fit)
    {
        QRectF rect = scene->itemsBoundingRect();
        rect.adjust(-rect.width() * 0.1, -rect.height() * 0.1, rect.width() * 0.1, rect.height() * 0.1);
        scene->setSceneRect(rect);
        m_view->fitInView(rect, Qt::KeepAspectRatio);
    }

    QString info = tr("Naad 1: %1   Naad 2: %2   Verschil: %3")
                       .arg(Text(Units(length1)), Text(Units(length2)), Text(Units(length2 - length1)));
    if (m_walk)
    {
        info += tr("   Gelopen: %1").arg(Text(Units(distance)));
        if (distance > qMin(length1, length2))
        {
            info += tr("   (einde van de kortste naad bereikt)");
        }
    }
    m_info->setText(info);
}

//---------------------------------------------------------------------------------------------------------------------
VVariantDialog::VVariantDialog(VPattern *doc, const VContainer *data, QWidget *parent)
  : QDialog(parent),
    m_doc(doc),
    m_data(data),
    m_table(new QTableWidget(this))
{
    setObjectName(QStringLiteral("VVariantDialog"));
    setWindowTitle(tr("Variant - delen voor productie"));
    resize(760, 420);

    auto *layout = new QVBoxLayout(this);
    auto *help = new QLabel(tr("Lijst van alle patroondelen met aantal en stofsoort. Aantal, stof, letter en vouw zijn "
                               "aan te passen. Sla de lijst op als CSV voor de snijplanning."),
                            this);
    help->setWordWrap(true);
    layout->addWidget(help);

    m_table->setObjectName(QStringLiteral("table"));
    m_table->setColumnCount(6);
    m_table->setHorizontalHeaderLabels(
        {tr("Patroondeel"), tr("Letter"), tr("Aantal"), tr("Stofsoort"), tr("Aan de vouw"), tr("In lay-out")});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    const QMap<int, QString> materials = doc->GetPatternMaterials();
    QVector<quint32> ids;
    const QHash<quint32, VPiece> *pieces = data->DataPieces();
    for (auto i = pieces->cbegin(); i != pieces->cend(); ++i)
    {
        ids.append(i.key());
    }
    std::sort(ids.begin(), ids.end());
    for (const quint32 id : std::as_const(ids))
    {
        const VPiece piece = data->GetPiece(id);
        const VPieceLabelData &label = piece.GetPieceLabelData();
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        QTableWidgetItem *name = ReadOnly(piece.GetName());
        name->setData(Qt::UserRole, id);
        m_table->setItem(row, 0, name);
        m_table->setItem(row, 1, new QTableWidgetItem(label.GetLetter()));
        m_table->setItem(row, 2, new QTableWidgetItem(QString::number(label.GetQuantity())));
        m_table->setItem(row, 3, new QTableWidgetItem(materials.value(label.GetNoBufferMaterial())));
        for (int column = 4; column < 6; ++column)
        {
            auto *check = ReadOnly(QString());
            check->setFlags(check->flags() | Qt::ItemIsUserCheckable);
            check->setCheckState((column == 4 ? label.IsOnFold() : piece.IsInLayout()) ? Qt::Checked : Qt::Unchecked);
            m_table->setItem(row, column, check);
        }
    }
    layout->addWidget(m_table, 1);

    QDialogButtonBox *buttons = Buttons(this, tr("Opslaan in patroon"), QStringLiteral("save"));
    QPushButton *csv = buttons->addButton(tr("CSV opslaan..."), QDialogButtonBox::ActionRole);
    connect(csv, &QPushButton::clicked, this, [this]() { ExportTable(m_table, tr("variant"), this); });
    connect(buttons, &QDialogButtonBox::accepted, this, &VVariantDialog::Save);
    layout->addWidget(buttons);
}

//---------------------------------------------------------------------------------------------------------------------
void VVariantDialog::Save()
{
    for (int row = 0; row < m_table->rowCount(); ++row)
    {
        bool ok = false;
        const int quantity = m_table->item(row, 2)->text().toInt(&ok);
        if (!ok || quantity < 1 || quantity > 999)
        {
            QMessageBox::warning(this,
                                 windowTitle(),
                                 tr("Het aantal bij %1 moet een getal van 1 tot 999 zijn.")
                                     .arg(m_table->item(row, 0)->text()));
            return;
        }
    }

    QMap<int, QString> materials = m_doc->GetPatternMaterials();
    const int oldCount = static_cast<int>(materials.size());
    QUndoStack *undoStack = VAbstractApplication::VApp()->getUndoStack();
    undoStack->beginMacro(tr("variant"));
    for (int row = 0; row < m_table->rowCount(); ++row)
    {
        const quint32 id = m_table->item(row, 0)->data(Qt::UserRole).toUInt();
        const VPiece oldPiece = m_data->GetPiece(id);
        VPiece newPiece = oldPiece;
        VPieceLabelData &label = newPiece.GetPieceLabelData();
        label.SetLetter(m_table->item(row, 1)->text());
        label.SetQuantity(static_cast<quint16>(m_table->item(row, 2)->text().toInt()));
        label.SetOnFold(m_table->item(row, 4)->checkState() == Qt::Checked);
        newPiece.SetInLayout(m_table->item(row, 5)->checkState() == Qt::Checked);

        if (const QString material = m_table->item(row, 3)->text().trimmed(); !material.isEmpty())
        {
            int key = materials.key(material, 0);
            if (key == 0)
            {
                key = materials.isEmpty() ? 1 : materials.lastKey() + 1;
                materials.insert(key, material);
            }
            label.SetNoBufferMaterial(key);
        }
        else
        {
            label.SetNoBufferMaterial(0);
        }
        undoStack->push(new SavePieceOptions(oldPiece, newPiece, m_doc, id));
    }
    undoStack->endMacro();
    if (materials.size() != oldCount)
    {
        m_doc->SetPatternMaterials(materials);
    }
    accept();
}

//---------------------------------------------------------------------------------------------------------------------
VCorrespondenceDialog::VCorrespondenceDialog(const QStringList &sizes,
                                             const QHash<quint32, QStringList> &current,
                                             const QVector<QPair<quint32, QString>> &pieces,
                                             QWidget *parent)
  : QDialog(parent),
    m_sizes(sizes),
    m_table(new QTableWidget(static_cast<int>(pieces.size()), static_cast<int>(sizes.size()), this))
{
    setObjectName(QStringLiteral("VCorrespondenceDialog"));
    setWindowTitle(tr("Size Correspondence - delen per maat"));
    resize(620, 360);
    auto *layout = new QVBoxLayout(this);
    auto *help
        = new QLabel(tr("Vink aan in welke maten een patroondeel gebruikt wordt. In de andere maten gaat het deel "
                        "automatisch uit de lay-out."),
                     this);
    help->setWordWrap(true);
    layout->addWidget(help);

    m_table->setObjectName(QStringLiteral("table"));
    m_table->setHorizontalHeaderLabels(sizes);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    for (int row = 0; row < pieces.size(); ++row)
    {
        auto *header = new QTableWidgetItem(pieces.at(row).second);
        header->setData(Qt::UserRole, pieces.at(row).first);
        m_table->setVerticalHeaderItem(row, header);
        for (int column = 0; column < sizes.size(); ++column)
        {
            auto *check = ReadOnly(QString());
            check->setFlags(check->flags() | Qt::ItemIsUserCheckable);
            const bool used = !current.contains(pieces.at(row).first)
                              || current.value(pieces.at(row).first).contains(sizes.at(column));
            check->setCheckState(used ? Qt::Checked : Qt::Unchecked);
            m_table->setItem(row, column, check);
        }
    }
    layout->addWidget(m_table, 1);
    QDialogButtonBox *buttons = Buttons(this, tr("Toepassen"), QStringLiteral("apply"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    layout->addWidget(buttons);
}

//---------------------------------------------------------------------------------------------------------------------
auto VCorrespondenceDialog::Result() const -> QHash<quint32, QStringList>
{
    QHash<quint32, QStringList> result;
    for (int row = 0; row < m_table->rowCount(); ++row)
    {
        QStringList used;
        for (int column = 0; column < m_table->columnCount(); ++column)
        {
            if (m_table->item(row, column)->checkState() == Qt::Checked)
            {
                used.append(m_sizes.at(column));
            }
        }
        if (used.size() != m_sizes.size())
        {
            result.insert(m_table->verticalHeaderItem(row)->data(Qt::UserRole).toUInt(), used);
        }
    }
    return result;
}

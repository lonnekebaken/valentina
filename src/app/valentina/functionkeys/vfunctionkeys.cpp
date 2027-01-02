/************************************************************************
 **
 **  @file   vfunctionkeys.cpp
 **  @date   January 2, 2027
 **
 **  @brief  Function key bar F1 - F8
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
#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainter>
#include <QScopeGuard>
#include <QShortcut>
#include <QTabBar>
#include <QTabWidget>
#include <QToolBar>
#include <QUndoStack>

#include "../ifc/ifcdef.h"
#include "../vgeometry/vabstractcurve.h"
#include "../vgeometry/vpointf.h"
#include "../vmisc/exception/vexception.h"
#include "../vmisc/vabstractvalapplication.h"
#include "../vpatterndb/vcontainer.h"
#include "../vpatterndb/vpiece.h"
#include "../vtools/undocommands/savepieceoptions.h"
#include "../vwidgets/vmaingraphicsscene.h"
#include "../xml/vpattern.h"
#include "vpatternedit.h"

namespace
{
const QString correspondenceName = QStringLiteral("#maatdelen"); // NOLINT

//---------------------------------------------------------------------------------------------------------------------
class VBusy
{
public:
    explicit VBusy(bool &flag)
      : m_flag(flag),
        m_old(flag)
    {
        m_flag = true;
        QApplication::setOverrideCursor(Qt::WaitCursor);
    }
    ~VBusy()
    {
        m_flag = m_old;
        QApplication::restoreOverrideCursor();
    }

private:
    Q_DISABLE_COPY_MOVE(VBusy) // NOLINT
    bool &m_flag;
    bool m_old;
};
} // namespace

//---------------------------------------------------------------------------------------------------------------------
VNestItem::VNestItem(QVector<Contour> contours)
  : m_contours(std::move(contours))
{
    for (const Contour &contour : std::as_const(m_contours))
    {
        m_rect = m_rect.united(contour.path.boundingRect());
    }
    m_rect.adjust(-2, -2, 2, 2);
    setAcceptedMouseButtons(Qt::NoButton);
    setZValue(1000);
}

//---------------------------------------------------------------------------------------------------------------------
void VNestItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option)
    Q_UNUSED(widget)
    painter->setBrush(Qt::NoBrush);
    for (const Contour &contour : std::as_const(m_contours))
    {
        QPen pen(contour.color, contour.base ? 2.5 : 1.3);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->drawPath(contour.path);
    }
}

//---------------------------------------------------------------------------------------------------------------------
VFunctionKeys::VFunctionKeys(VFunctionKeysHost host)
  : QObject(host.window),
    m_host(std::move(host)),
    m_bar(new QToolBar(tr("Functietoetsen F1 - F8"), m_host.window)),
    m_tabs(new QTabWidget(m_bar)),
    m_size(new QComboBox(m_bar))
{
    m_bar->setObjectName(QStringLiteral("toolBarFunctionKeys"));
    m_bar->setAllowedAreas(Qt::TopToolBarArea | Qt::BottomToolBarArea);
    m_bar->setMovable(true);
    m_tabs->setObjectName(QStringLiteral("functionKeyTabs"));
    m_tabs->setDocumentMode(true);
    m_bar->addWidget(m_tabs);

    auto *corner = new QWidget(m_tabs);
    auto *layout = new QHBoxLayout(corner);
    layout->setContentsMargins(6, 0, 6, 0);
    layout->addWidget(new QLabel(tr("Maat:"), corner));
    m_size->setObjectName(QStringLiteral("functionKeySize"));
    m_size->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_size->setToolTip(tr("De maat die getekend wordt. Importeer een maattabel bij F7."));
    layout->addWidget(m_size);
    m_tabs->setCornerWidget(corner);
    connect(m_size, QOverload<int>::of(&QComboBox::activated), this, &VFunctionKeys::SelectSize);

    CreateF1();
    CreateF2();
    CreateF3();
    CreateF4();
    CreateF5();
    CreateF6();
    CreateF7();
    CreateF8();

    for (int i = 0; i < m_tabs->count(); ++i)
    {
        auto *shortcut = new QShortcut(QKeySequence(Qt::Key_F1 + i), m_host.window);
        connect(shortcut,
                &QShortcut::activated,
                this,
                [this, i]()
                {
                    m_bar->show();
                    m_tabs->setCurrentIndex(i);
                });
    }

    m_host.window->addToolBarBreak(Qt::TopToolBarArea);
    m_host.window->addToolBar(Qt::TopToolBarArea, m_bar);
    connect(m_host.doc,
            &VPattern::FullUpdateFromFile,
            this,
            [this]()
            {
                if (!m_busy)
                {
                    PatternParsed();
                }
            });
    RefreshSizes();
    m_bar->setEnabled(false); // until there is a pattern
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::SetEnabled(bool enabled)
{
    m_bar->setEnabled(enabled);
    if (!enabled && !m_busy && !m_dialog.isNull())
    {
        m_dialog->close();
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::AddTab(const QString &name)
{
    auto *bar = new QToolBar(m_tabs);
    bar->setObjectName(QStringLiteral("functionKeyBar%1").arg(m_tabs->count() + 1));
    bar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    bar->setMovable(false);
    m_tabs->addTab(bar, name);
    m_tabs->setTabToolTip(m_tabs->count() - 1, tr("Sneltoets F%1").arg(m_tabs->count()));
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::AddTool(const QString &name, const QString &toolTip, const std::function<void()> &run)
{
    auto *bar = qobject_cast<QToolBar *>(m_tabs->widget(m_tabs->count() - 1));
    QAction *action = bar->addAction(name);
    action->setObjectName(QStringLiteral("functionKey_%1_%2").arg(m_tabs->count()).arg(name));
    action->setToolTip(QStringLiteral("<b>%1</b><br/>%2").arg(name.toHtmlEscaped(), toolTip.toHtmlEscaped()));
    connect(action,
            &QAction::triggered,
            this,
            [this, run]()
            {
                if (VAbstractValApplication::VApp()->getOpeningPattern())
                {
                    return; // the events keep running while a file loads
                }
                try
                {
                    run();
                }
                catch (const VException &e)
                {
                    QMessageBox::information(m_host.window, tr("Functietoetsen"), e.ErrorMessage());
                }
            });
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::AddExisting(const QString &name, const QString &toolTip, const QString &action)
{
    AddTool(name,
            toolTip,
            [this, action]()
            {
                if (!m_dialog.isNull())
                {
                    m_dialog->close();
                }
                m_host.prepare(false);
                m_host.actions.value(action)->trigger();
            });
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::AddForm(const QString &name, const QString &toolTip, const std::function<VFunctionSpec()> &spec)
{
    AddTool(name,
            toolTip,
            [this, name, toolTip, spec]()
            {
                VFunctionSpec form = spec();
                form.title = name;
                if (form.help.isEmpty())
                {
                    form.help = toolTip;
                }
                ShowForm(form);
            });
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::ShowForm(VFunctionSpec spec)
{
    m_host.prepare(spec.details);
    const bool details = spec.details;
    if (details)
    {
        // The objects of a piece are known only while its own pattern block is active.
        spec.apply = [this, apply = spec.apply](const Values &values) -> QString
        {
            const quint32 piece = values.OptionalId(QStringLiteral("piece"));
            m_host.activate(piece == NULL_ID ? QString() : BlockOfPiece(piece));
            const auto guard = qScopeGuard([this]() { m_host.activate(QString()); });
            return apply(values);
        };
    }
    auto *dialog = new VFunctionDialog(std::move(spec), m_host.doc, m_host.data, m_host.window);
    dialog->ConnectScene(details ? m_host.sceneDetails : m_host.sceneDraw);
    ShowDialog(dialog);
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::BlockOfPiece(quint32 piece) const -> QString
{
    const QDomNodeList details = m_host.doc->elementsByTagName(QStringLiteral("detail"));
    for (int i = 0; i < details.size(); ++i)
    {
        const QDomElement detail = details.at(i).toElement();
        if (detail.attribute(VDomDocument::AttrId).toUInt() == piece)
        {
            return detail.parentNode().parentNode().toElement().attribute(VAbstractPattern::AttrName);
        }
    }
    return {};
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::ShowDialog(QDialog *dialog)
{
    if (!m_dialog.isNull())
    {
        m_dialog->close();
    }
    m_dialog = dialog;
    dialog->setModal(false);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();

    // Keep the drawing free: the user has to click in it.
    const QRect window = m_host.window->geometry();
    dialog->move(window.right() - dialog->frameGeometry().width() - 20, window.top() + 170);
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::PatternParsed()
{
    // Objects that do not exist any more cannot stay pinned.
    const auto *objects = m_host.data->CalculationGObjects();
    for (auto i = m_pins.begin(); i != m_pins.end();)
    {
        i = objects->count(*i) == 0 ? m_pins.erase(i) : std::next(i);
    }

    if (m_busy)
    {
        return;
    }
    RefreshSizes();
    if (auto *dialog = qobject_cast<VFunctionDialog *>(m_dialog.data()); dialog != nullptr)
    {
        dialog->RefreshObjects();
    }
    if (m_showNest)
    {
        // Measuring all sizes parses again. Do that after the running parse.
        QMetaObject::invokeMethod(this, [this]() { RefreshNest(); }, Qt::QueuedConnection);
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::Parse()
{
    QString error;
    if (!m_host.parse(error))
    {
        throw VException(tr("Dit kan niet met deze invoer: %1").arg(error));
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::Edit(const QString &text, const std::function<void(VPatternEdit &)> &change)
{
    {
        const VBusy busy(m_busy);
        VPatternEdit edit(m_host.doc, m_host.data);
        edit.Begin();
        try
        {
            change(edit);
            Parse();
        }
        catch (...)
        {
            edit.Rollback();
            QString error;
            m_host.parse(error);
            throw;
        }
        edit.Commit(text);
        m_host.doc->haveLiteChange();
    }
    PatternParsed();
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::EditPiece(quint32 id, const QString &text, const std::function<void(VPiece &)> &change)
{
    const VPiece oldPiece = m_host.data->GetPiece(id);
    VPiece newPiece = oldPiece;
    change(newPiece);
    auto *command = new SavePieceOptions(oldPiece, newPiece, m_host.doc, id);
    command->setText(text);
    VAbstractApplication::VApp()->getUndoStack()->push(command);
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::Position(quint32 id) const -> QPointF
{
    return static_cast<QPointF>(*m_host.data->GeometricObject<VPointF>(id));
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::Name(quint32 id) const -> QString
{
    return m_host.data->GetGObject(id)->name();
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ToUnit(qreal pixels) const -> qreal
{
    return VAbstractValApplication::VApp()->fromPixel(pixels);
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Name of the variable with the distance between two points. Makes sure that the variable exists. */
auto VFunctionKeys::LineVariable(VPatternEdit &edit, quint32 p1, quint32 p2) const -> QString
{
    edit.Line(p1, p2, TypeLineNone);
    return QStringLiteral("Line_%1_%2").arg(edit.PointName(p1), edit.PointName(p2));
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::AngleVariable(VPatternEdit &edit, quint32 p1, quint32 p2) const -> QString
{
    return QStringLiteral("Angle") + LineVariable(edit, p1, p2);
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::DocumentOrder(const VPatternEdit &edit) const -> QVector<quint32>
{
    QVector<quint32> order;
    QDomElement element = edit.Calculation().firstChildElement();
    while (!element.isNull())
    {
        order.append(element.attribute(VDomDocument::AttrId).toUInt());
        if (element.attribute(AttrType) == QLatin1String("trueDarts"))
        {
            order.append(element.attribute(AttrPoint1).toUInt());
            order.append(element.attribute(AttrPoint2).toUInt());
        }
        QDomElement item = element.firstChildElement(QStringLiteral("destination")).firstChildElement();
        while (!item.isNull())
        {
            order.append(item.attribute(AttrIdObject).toUInt());
            item = item.nextSiblingElement();
        }
        element = element.nextSiblingElement();
    }
    return order;
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief The points themselves and the points that the curves go through. */
auto VFunctionKeys::PointsOf(const VPatternEdit &edit, const QVector<quint32> &objects) const -> QVector<quint32>
{
    QVector<quint32> points;
    const auto Add = [&points, this](quint32 id)
    {
        if (id != NULL_ID && !points.contains(id) && m_host.data->CalculationGObjects()->count(id) != 0)
        {
            points.append(id);
        }
    };
    for (const quint32 id : objects)
    {
        if (m_host.data->GetGObject(id)->getType() == GOType::Point)
        {
            Add(id);
            continue;
        }
        const QDomElement element = edit.Find(id);
        bool found = false;
        for (const QString &attribute :
             {AttrPoint1, QStringLiteral("point2"), QStringLiteral("point3"), AttrPoint4, AttrCenter})
        {
            found = found || element.hasAttribute(attribute);
            Add(element.attribute(attribute).toUInt());
        }
        QDomElement point = element.firstChildElement();
        while (!point.isNull())
        {
            found = found || point.hasAttribute(AttrPSpline);
            Add(point.attribute(AttrPSpline).toUInt());
            point = point.nextSiblingElement();
        }
        if (!found)
        {
            throw VException(tr("%1 is afgeleid van een ander object en heeft geen eigen punten. Kies het "
                                "oorspronkelijke object.")
                                 .arg(Name(id)));
        }
    }
    return points;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ObjectsOfPiece(VPatternEdit &edit, quint32 piece) const -> QVector<quint32>
{
    const VContourEdit contour(edit, m_host.doc, m_host.data, piece);
    return VContourEdit::Objects(contour.Items(), contour.Paths());
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::Selection(VPatternEdit &edit, const Values &values) const -> QVector<quint32>
{
    QVector<quint32> objects = values.Ids(QStringLiteral("objects"));
    if (const quint32 piece = values.OptionalId(QStringLiteral("wholePiece")); piece != NULL_ID)
    {
        const QVector<quint32> pieceObjects = ObjectsOfPiece(edit, piece);
        for (const quint32 id : pieceObjects)
        {
            if (!objects.contains(id))
            {
                objects.append(id);
            }
        }
    }
    if (objects.isEmpty())
    {
        throw VException(tr("Kies minstens één punt of curve, of een heel patroondeel."));
    }
    return objects;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::PinnedPositions() const -> QHash<quint32, QPointF>
{
    QHash<quint32, QPointF> positions;
    for (const quint32 id : m_pins)
    {
        if (m_host.data->CalculationGObjects()->count(id) != 0)
        {
            positions.insert(id, Position(id));
        }
    }
    return positions;
}

//---------------------------------------------------------------------------------------------------------------------
/**
 * @brief Moves points to a place. Scene coordinates in pixels.
 *
 * A point can depend on another one that moves too. Every pass brings at least the next point in the chain to its
 * place.
 */
void VFunctionKeys::PlacePoints(VPatternEdit &edit, const QHash<quint32, QPointF> &targets)
{
    for (int pass = 0; pass <= targets.size() + 1; ++pass)
    {
        bool changed = false;
        for (auto i = targets.cbegin(); i != targets.cend(); ++i)
        {
            const QPointF difference = i.value() - Position(i.key());
            if (qAbs(difference.x()) > 0.005 || qAbs(difference.y()) > 0.005)
            {
                edit.Shift(i.key(),
                           QString::number(ToUnit(difference.x()), 'f', 6),
                           QString::number(-ToUnit(difference.y()), 'f', 6));
                changed = true;
            }
        }
        if (!changed)
        {
            return;
        }
        Parse();
    }
    throw VException(tr("De punten hangen zo van elkaar af dat ze niet allemaal op hun plaats kunnen komen."));
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::PointField(const QString &key, const QString &label, bool optional) -> VFunctionField
{
    return {key, label, VFieldType::Point, {}, {}, optional};
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::FormulaField(const QString &key, const QString &label, const QString &value, bool optional)
    -> VFunctionField
{
    return {key, label, VFieldType::Formula, value, {}, optional};
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::ObjectsField() -> VFunctionField
{
    return {QStringLiteral("objects"), tr("Punten en curves"), VFieldType::Objects, {}, {}, false};
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::WholePieceField() -> VFunctionField
{
    return {QStringLiteral("wholePiece"), tr("Of een heel deel"), VFieldType::Piece, {}, {}, true};
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::PieceField() -> VFunctionField
{
    return {QStringLiteral("piece"), tr("Patroondeel"), VFieldType::Piece, {}, {}, false};
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::NodeField(const QString &key, const QString &label, bool optional) -> VFunctionField
{
    return {key, label, VFieldType::Node, {}, {}, optional};
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::NameField(const QString &value) -> VFunctionField
{
    return {QStringLiteral("name"), tr("Naam nieuw deel"), VFieldType::Text, value, {}, false};
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::OriginalField() -> VFunctionField
{
    return {QStringLiteral("hide"), tr("Oorspronkelijk deel uit de lay-out halen"), VFieldType::Check, true, {}, false};
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::Evolution() const -> VEvolution
{
    return VEvolution::FromDescription(VPatternEdit::Increments(m_host.doc).value(VEvolution::SizeVariable()).second);
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::RequireEvolution() const -> VEvolution
{
    const VEvolution evolution = Evolution();
    if (!evolution.IsValid())
    {
        throw VException(tr("Dit patroon heeft nog geen maattabel. Importeer er eerst een met F7 - Imp. EVT."));
    }
    return evolution;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::SizeNames() const -> QStringList
{
    const VEvolution evolution = Evolution();
    return evolution.IsValid() ? evolution.sizes : m_host.dimensionSizes();
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::CurrentSize() const -> int
{
    return Evolution().IsValid() ? VPatternEdit::Increments(m_host.doc).value(VEvolution::SizeVariable()).first.toInt()
                                 : m_host.dimensionIndex();
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::BaseSize() const -> int
{
    const VEvolution evolution = Evolution();
    return evolution.IsValid() ? evolution.base : qMax(0, m_host.dimensionIndex());
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::RefreshSizes()
{
    const QSignalBlocker blocker(m_size);
    const QStringList sizes = SizeNames();
    m_size->clear();
    m_size->addItems(sizes);
    m_size->setCurrentIndex(CurrentSize());
    m_size->setEnabled(!sizes.isEmpty());
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::SwitchSize(int index)
{
    if (const VEvolution evolution = Evolution(); evolution.IsValid())
    {
        VPatternEdit(m_host.doc, m_host.data)
            .SetIncrement(VEvolution::SizeVariable(), QString::number(index), evolution.ToDescription(), true);
        m_host.doc->LiteParseTree(Document::FullLiteParse);
    }
    else
    {
        m_host.setDimension(index);
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::SelectSize(int index)
{
    {
        const VBusy busy(m_busy);
        SwitchSize(index);
        if (ApplyCorrespondence())
        {
            QString error;
            m_host.parse(error);
        }
        else
        {
            m_host.doc->RefreshPieceGeometry();
        }
        m_host.doc->haveLiteChange();
    }
    PatternParsed();
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::WalkSizes(const std::function<void(int)> &visitor) -> QStringList
{
    const QStringList sizes = SizeNames();
    if (sizes.isEmpty())
    {
        visitor(0);
        return {tr("Maat")};
    }

    const VBusy busy(m_busy);
    const int current = CurrentSize();
    for (int i = 0; i < sizes.size(); ++i)
    {
        SwitchSize(i);
        visitor(i);
    }
    SwitchSize(current);
    return sizes;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::MeasureGrowth(const QVector<quint32> &points) -> Growth
{
    Growth growth;
    WalkSizes(
        [this, &points, &growth](int)
        {
            for (const quint32 id : points)
            {
                const QPointF position = Position(id);
                growth[id].append(QPointF(ToUnit(position.x()), -ToUnit(position.y())));
            }
        });
    const int base = BaseSize();
    for (auto &positions : growth)
    {
        const QPointF origin = positions.value(base);
        for (QPointF &position : positions)
        {
            position -= origin;
        }
    }
    return growth;
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Sets the total growth of points. The growth that a point already has by its construction counts too. */
void VFunctionKeys::SetGrowth(VPatternEdit &edit, const Growth &targets)
{
    const VEvolution evolution = RequireEvolution();
    const int count = static_cast<int>(evolution.sizes.size());

    QHash<quint32, QVector<qreal>> rulesX;
    QHash<quint32, QVector<qreal>> rulesY;
    QHash<quint32, QString> names;
    const auto Write = [&](quint32 id)
    {
        for (const bool x : {true, false})
        {
            const QVector<qreal> values = x ? rulesX.value(id) : rulesY.value(id);
            edit.SetIncrement(VEvolution::RuleVariable(id, x),
                              VEvolution::RuleFormula(values),
                              VEvolution::RuleDescription(names.value(id), x, values));
        }
    };

    const VIncrementStates increments = VPatternEdit::Increments(m_host.doc);
    for (auto i = targets.cbegin(); i != targets.cend(); ++i)
    {
        names.insert(i.key(), Name(i.key()));
        for (const bool x : {true, false})
        {
            QVector<qreal> values = VEvolution::RuleValues(
                increments.value(VEvolution::RuleVariable(i.key(), x)).second);
            values.resize(count);
            (x ? rulesX : rulesY).insert(i.key(), values);
        }
        Write(i.key());
        edit.Grade(i.key());
    }
    Parse();

    for (int pass = 0; pass <= targets.size() + 1; ++pass)
    {
        const Growth actual = MeasureGrowth(targets.keys().toVector());
        bool changed = false;
        for (auto i = targets.cbegin(); i != targets.cend(); ++i)
        {
            for (int size = 0; size < count; ++size)
            {
                const QPointF difference = i.value().value(size) - actual.value(i.key()).value(size);
                if (qAbs(difference.x()) > 0.0005 || qAbs(difference.y()) > 0.0005)
                {
                    rulesX[i.key()][size] += difference.x();
                    rulesY[i.key()][size] += difference.y();
                    changed = true;
                }
            }
            Write(i.key());
        }
        if (!changed)
        {
            return;
        }
    }
    throw VException(tr("De punten hangen zo van elkaar af dat de gradatie niet klopt te krijgen."));
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::ReplaceEvolution(VPatternEdit &edit,
                                     const VEvolution &evolution,
                                     const std::function<QVector<qreal>(const QVector<qreal> &)> &convert)
{
    const VIncrementStates increments = VPatternEdit::Increments(m_host.doc);
    for (auto i = increments.cbegin(); i != increments.cend(); ++i)
    {
        if (i.key().startsWith(QLatin1String("#gx_")) || i.key().startsWith(QLatin1String("#gy_")))
        {
            const QVector<qreal> old = VEvolution::RuleValues(i.value().second);
            const QVector<qreal> values = convert ? convert(old) : old;
            const QString head = i.value().second.left(i.value().second.lastIndexOf(QChar('|')));
            const QString full = VEvolution::RuleDescription(QString(), true, values);
            edit.SetIncrement(i.key(), VEvolution::RuleFormula(values), head + full.mid(full.lastIndexOf(QChar('|'))));
        }
    }
    edit.SetIncrement(VEvolution::SizeVariable(), QString::number(evolution.base), evolution.ToDescription(), true);
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionKeys::Correspondence() const -> QHash<quint32, QStringList>
{
    QHash<quint32, QStringList> result;
    const QString text = VPatternEdit::Increments(m_host.doc).value(correspondenceName).second;
    const QStringList items = text.mid(text.indexOf(QChar('|')) + 1).split(QChar('|'));
    for (const QString &item : items)
    {
        if (const auto index = item.indexOf(QChar('=')); index > 0)
        {
            const QString sizes = item.mid(index + 1);
            result.insert(item.left(index).toUInt(), sizes.isEmpty() ? QStringList() : sizes.split(QChar(';')));
        }
    }
    return result;
}

//---------------------------------------------------------------------------------------------------------------------
/** @brief Puts pieces in or out of the layout for the current size. Returns true when something changed. */
auto VFunctionKeys::ApplyCorrespondence() -> bool
{
    const QHash<quint32, QStringList> pieces = Correspondence();
    const QString size = SizeNames().value(CurrentSize());
    bool changed = false;
    const QDomNodeList details = m_host.doc->elementsByTagName(QStringLiteral("detail"));
    for (int i = 0; i < details.size(); ++i)
    {
        QDomElement detail = details.at(i).toElement();
        const quint32 id = detail.attribute(VDomDocument::AttrId).toUInt();
        if (pieces.contains(id))
        {
            const QString inLayout = pieces.value(id).contains(size) ? trueStr : falseStr;
            changed = changed || detail.attribute(QStringLiteral("inLayout"), trueStr) != inLayout;
            detail.setAttribute(QStringLiteral("inLayout"), inLayout);
        }
    }
    return changed;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::ClearNest()
{
    for (const QPointer<VNestItem> &item : std::as_const(m_nest))
    {
        delete item.data();
    }
    m_nest.clear();
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::ShowNest(bool show)
{
    m_showNest = show;
    if (!show)
    {
        ClearNest();
        return;
    }
    if (SizeNames().size() < 2)
    {
        m_showNest = false;
        QMessageBox::information(m_host.window,
                                 tr("Nest Visualization"),
                                 tr("Er zijn geen maten om te tonen. Importeer een maattabel met F7 - Imp. EVT of "
                                    "gebruik een maattabel met meerdere maten."));
        return;
    }
    RefreshNest();
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionKeys::RefreshNest()
{
    ClearNest();
    if (!m_showNest || m_busy || SizeNames().size() < 2)
    {
        return;
    }

    QVector<VNestItem::Contour> draft;
    QVector<VNestItem::Contour> details;
    const int base = BaseSize();
    const int count = static_cast<int>(SizeNames().size());
    WalkSizes(
        [this, &draft, &details, base, count](int size)
        {
            const QColor color = size == base ? QColor(20, 20, 20) : QColor::fromHsv(size * 300 / count, 220, 200);

            QPainterPath lines;
            const VPatternEdit edit(m_host.doc, m_host.data);
            QDomElement element = edit.Calculation().firstChildElement();
            while (!element.isNull())
            {
                const quint32 id = element.attribute(VDomDocument::AttrId).toUInt();
                const bool visible = element.attribute(AttrTypeLine, TypeLineNone) != TypeLineNone;
                if (element.tagName() == VDomDocument::TagLine && visible)
                {
                    lines.moveTo(Position(element.attribute(AttrFirstPoint).toUInt()));
                    lines.lineTo(Position(element.attribute(AttrSecondPoint).toUInt()));
                }
                else if (element.tagName() == VAbstractPattern::TagPoint && visible)
                {
                    const QString parent = element.hasAttribute(AttrBasePoint) ? AttrBasePoint : AttrFirstPoint;
                    if (element.hasAttribute(parent))
                    {
                        lines.moveTo(Position(element.attribute(parent).toUInt()));
                        lines.lineTo(Position(id));
                    }
                }
                else if (m_host.data->CalculationGObjects()->count(id) != 0
                         && element.attribute(AttrPenStyle, TypeLineLine) != TypeLineNone)
                {
                    const auto curve = qSharedPointerDynamicCast<VAbstractCurve>(m_host.data->GetGObject(id));
                    if (!curve.isNull())
                    {
                        lines.addPolygon(QPolygonF(curve->GetPoints()));
                    }
                }
                element = element.nextSiblingElement();
            }
            draft.append({lines, color, size == base});

            QPainterPath contours;
            const QVector<quint32> pieces = m_host.data->DataPieces()->keys().toVector();
            const QHash<quint32, QStringList> correspondence = Correspondence();
            const QString name = SizeNames().value(size);
            for (const quint32 id : pieces)
            {
                if (!m_host.data->DataPieces()->contains(id)
                    || (correspondence.contains(id) && !correspondence.value(id).contains(name)))
                {
                    continue;
                }
                const VPiece piece = m_host.data->GetPiece(id);
                contours.addPath(piece.FullMainPathPath(m_host.data).translated(piece.GetMx(), piece.GetMy()));
            }
            details.append({contours, color, size == base});
        });
    m_host.doc->RefreshPieceGeometry();

    for (const auto &nest : {qMakePair(m_host.sceneDraw, draft), qMakePair(m_host.sceneDetails, details)})
    {
        auto *item = new VNestItem(nest.second);
        item->setObjectName(QStringLiteral("functionKeyNest"));
        nest.first->addItem(item);
        m_nest.append(item);
    }
}

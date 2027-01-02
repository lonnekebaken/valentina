/************************************************************************
 **
 **  @file   vfunctiondialog.cpp
 **  @date   January 2, 2027
 **
 **  @brief  Input form of a function key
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
#include "vfunctiondialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "../ifc/exception/vexceptionbadid.h"
#include "../qmuparser/qmuparsererror.h"
#include "../qmuparser/qmutokenparser.h"
#include "../vgeometry/vabstractcurve.h"
#include "../vgeometry/vpointf.h"
#include "../vmisc/exception/vexception.h"
#include "../vmisc/vabstractvalapplication.h"
#include "../vmisc/vcommonsettings.h"
#include "../vpatterndb/calculator.h"
#include "../vpatterndb/variables/vinternalvariable.h"
#include "../vpatterndb/vcontainer.h"
#include "../vpatterndb/vpiece.h"
#include "../vpatterndb/vpiecenode.h"
#include "../vpatterndb/vpiecepath.h"
#include "../vpatterndb/vtranslatevars.h"
#include "../vwidgets/vmaingraphicsscene.h"
#include "../xml/vpattern.h"

namespace
{
//---------------------------------------------------------------------------------------------------------------------
auto IsPoint(const QSharedPointer<VGObject> &object) -> bool
{
    return object->getType() == GOType::Point;
}

//---------------------------------------------------------------------------------------------------------------------
auto IsCurve(const QSharedPointer<VGObject> &object) -> bool
{
    return object->getType() != GOType::Point && object->getType() != GOType::PlaceLabel
           && object->getType() != GOType::Unknown;
}

//---------------------------------------------------------------------------------------------------------------------
auto IsPicked(VFieldType type) -> bool
{
    return type == VFieldType::Point || type == VFieldType::Curve || type == VFieldType::Objects
           || type == VFieldType::Piece || type == VFieldType::Node;
}

//---------------------------------------------------------------------------------------------------------------------
auto OsSeparator() -> bool
{
    return VAbstractApplication::VApp()->Settings()->GetOsSeparator();
}

//---------------------------------------------------------------------------------------------------------------------
void Select(QComboBox *combo, quint32 id)
{
    if (const int index = combo->findData(id); index != -1)
    {
        combo->setCurrentIndex(index);
    }
}
} // namespace

//---------------------------------------------------------------------------------------------------------------------
VFunctionValues::VFunctionValues(QHash<QString, QVariant> values, QHash<QString, QString> labels, const VContainer *data)
  : m_values(std::move(values)),
    m_labels(std::move(labels)),
    m_data(data)
{
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionValues::OptionalId(const QString &key) const -> quint32
{
    return m_values.value(key).toUInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionValues::Id(const QString &key) const -> quint32
{
    const quint32 id = OptionalId(key);
    if (id == NULL_ID)
    {
        throw VException(VFunctionDialog::tr("Kies eerst: %1.").arg(m_labels.value(key)));
    }
    return id;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionValues::Ids(const QString &key) const -> QVector<quint32>
{
    QVector<quint32> ids;
    const QVariantList list = m_values.value(key).toList();
    ids.reserve(list.size());
    for (const QVariant &value : list)
    {
        ids.append(value.toUInt());
    }
    return ids;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionValues::Formula(const QString &key) const -> QString
{
    QString formula = m_values.value(key).toString();
    formula.replace(QChar('\n'), QChar(' '));
    return VTranslateVars::TryFormulaFromUser(formula.trimmed(), OsSeparator());
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionValues::Number(const QString &key) const -> qreal
{
    Calculator calculator;
    return calculator.EvalFormula(m_data->DataVariables(), Formula(key));
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionValues::Text(const QString &key) const -> QString
{
    return m_values.value(key).toString();
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionValues::Choice(const QString &key) const -> int
{
    return m_values.value(key).toInt();
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionValues::Check(const QString &key) const -> bool
{
    return m_values.value(key).toBool();
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionValues::Table(const QString &key) const -> QVector<QVector<qreal>>
{
    QVector<QVector<qreal>> table;
    const QVariantList rows = m_values.value(key).toList();
    for (const QVariant &row : rows)
    {
        QVector<qreal> values;
        const QVariantList cells = row.toList();
        for (const QVariant &cell : cells)
        {
            bool ok = false;
            QString text = cell.toString().trimmed();
            text.replace(QChar(','), QChar('.'));
            values.append(text.isEmpty() ? 0 : text.toDouble(&ok));
            if (!ok && !text.isEmpty())
            {
                throw VException(VFunctionDialog::tr("'%1' is geen getal.").arg(cell.toString()));
            }
        }
        table.append(values);
    }
    return table;
}

//---------------------------------------------------------------------------------------------------------------------
VFunctionDialog::VFunctionDialog(VFunctionSpec spec, VPattern *doc, const VContainer *data, QWidget *parent)
  : QDialog(parent),
    m_spec(std::move(spec)),
    m_doc(doc),
    m_data(data)
{
    setObjectName(QStringLiteral("VFunctionDialog"));
    setWindowTitle(m_spec.title);
    setAttribute(Qt::WA_DeleteOnClose);
    setModal(false);

    auto *layout = new QVBoxLayout(this);
    auto *help = new QLabel(m_spec.help, this);
    help->setWordWrap(true);
    layout->addWidget(help);

    auto *form = new QFormLayout;
    layout->addLayout(form);
    for (const VFunctionField &field : std::as_const(m_spec.fields))
    {
        AddField(form, field);
    }

    m_result = new QLabel(this);
    m_result->setObjectName(QStringLiteral("result"));
    m_result->setWordWrap(true);
    m_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_result->hide();
    layout->addWidget(m_result);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *apply = buttons->addButton(tr("Toepassen"), QDialogButtonBox::ApplyRole);
    apply->setObjectName(QStringLiteral("apply"));
    apply->setDefault(true);
    QPushButton *close = buttons->addButton(tr("Sluiten"), QDialogButtonBox::RejectRole);
    close->setObjectName(QStringLiteral("close"));
    close->setAutoDefault(false);
    connect(apply, &QPushButton::clicked, this, &VFunctionDialog::Apply);
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    layout->addWidget(buttons);

    RefreshObjects();
    ActivateNext(-1);
    setMinimumWidth(380);
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::ConnectScene(VMainGraphicsScene *scene)
{
    connect(scene, &VMainGraphicsScene::ChoosedObject, this, &VFunctionDialog::ObjectChosen);
    connect(scene, &VMainGraphicsScene::ItemByMouseRelease, this, &VFunctionDialog::EmptyPlaceClicked);
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionDialog::Field(const QString &key) const -> int
{
    for (int i = 0; i < m_spec.fields.size(); ++i)
    {
        if (m_spec.fields.at(i).key == key)
        {
            return i;
        }
    }
    return -1;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::AddField(QFormLayout *form, const VFunctionField &field)
{
    QWidget *widget = nullptr;
    const int index = Field(field.key);

    switch (field.type)
    {
        case VFieldType::Point:
        case VFieldType::Curve:
        case VFieldType::Piece:
        case VFieldType::Node:
        case VFieldType::InternalPath:
        {
            auto *combo = new QComboBox(this);
            combo->setEditable(true);
            combo->setInsertPolicy(QComboBox::NoInsert);
            combo->completer()->setCompletionMode(QCompleter::PopupCompletion);
            combo->completer()->setFilterMode(Qt::MatchContains);
            connect(combo, QOverload<int>::of(&QComboBox::activated), this, [this, index]() { ActivateNext(index); });
            if (field.type == VFieldType::Piece)
            {
                connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &VFunctionDialog::FillNodes);
            }
            if (field.key == m_spec.tableSource)
            {
                connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &VFunctionDialog::LoadTable);
            }
            widget = combo;
            break;
        }
        case VFieldType::Objects:
            widget = CreateObjects(field);
            break;
        case VFieldType::Formula:
        case VFieldType::PlainFormula:
        {
            const QString formula = field.value.toString();
            auto *edit = new QLineEdit(formula.isEmpty() ? formula
                                                         : VTranslateVars::TryFormulaToUser(formula, OsSeparator()),
                                       this);
            edit->setToolTip(tr("Getal of formule, in de eenheid van het patroon. Hoeken in graden."));
            widget = edit;
            break;
        }
        case VFieldType::Text:
            widget = new QLineEdit(field.value.toString(), this);
            break;
        case VFieldType::File:
            widget = CreateFile(field);
            break;
        case VFieldType::Choice:
        {
            auto *combo = new QComboBox(this);
            combo->addItems(field.options);
            combo->setCurrentIndex(field.value.toInt());
            widget = combo;
            break;
        }
        case VFieldType::Check:
        {
            auto *check = new QCheckBox(field.label, this);
            check->setChecked(field.value.toBool());
            widget = check;
            break;
        }
        case VFieldType::Table:
            widget = CreateTable();
            break;
        default:
            return;
    }

    if (widget->objectName().isEmpty())
    {
        widget->setObjectName(field.key);
    }
    if (!m_widgets.contains(field.key))
    {
        m_widgets.insert(field.key, widget);
    }

    if (field.type == VFieldType::Check || field.type == VFieldType::Table)
    {
        form->addRow(widget);
        return;
    }

    auto *label = new QLabel(field.optional ? tr("%1 (optioneel)").arg(field.label) : field.label, this);
    label->setObjectName(QStringLiteral("label_") + field.key);
    form->addRow(label, widget);
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionDialog::CreateObjects(const VFunctionField &field) -> QWidget *
{
    auto *box = new QWidget(this);
    box->setObjectName(QStringLiteral("box_") + field.key);
    auto *layout = new QHBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *list = new QListWidget(box);
    list->setObjectName(field.key);
    list->setMaximumHeight(110);
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    layout->addWidget(list);

    auto *buttons = new QVBoxLayout;
    auto *add = new QComboBox(box);
    add->setObjectName(QStringLiteral("add_") + field.key);
    add->setToolTip(tr("Object toevoegen. Klikken in de tekening kan ook."));
    buttons->addWidget(add);
    auto *remove = new QPushButton(tr("Verwijderen"), box);
    remove->setAutoDefault(false);
    buttons->addWidget(remove);
    auto *clear = new QPushButton(tr("Leegmaken"), box);
    clear->setAutoDefault(false);
    buttons->addWidget(clear);
    buttons->addStretch();
    layout->addLayout(buttons);

    connect(add,
            QOverload<int>::of(&QComboBox::activated),
            this,
            [this, add, list](int index)
            {
                if (index > 0)
                {
                    AddObject(list, add->itemData(index).toUInt());
                    add->setCurrentIndex(0);
                }
            });
    connect(remove, &QPushButton::clicked, list, [list]() { qDeleteAll(list->selectedItems()); });
    connect(clear, &QPushButton::clicked, list, &QListWidget::clear);

    m_widgets.insert(field.key, list);
    return box;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionDialog::CreateFile(const VFunctionField &field) -> QWidget *
{
    auto *box = new QWidget(this);
    box->setObjectName(QStringLiteral("box_") + field.key);
    auto *layout = new QHBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *edit = new QLineEdit(box);
    edit->setObjectName(field.key);
    auto *browse = new QPushButton(tr("Bladeren..."), box);
    browse->setAutoDefault(false);
    layout->addWidget(edit);
    layout->addWidget(browse);
    const QString filter = field.options.join(QStringLiteral(";;"));
    connect(browse,
            &QPushButton::clicked,
            this,
            [this, edit, filter]()
            {
                const QString file = QFileDialog::getOpenFileName(this, windowTitle(), QString(), filter);
                if (!file.isEmpty())
                {
                    edit->setText(file);
                }
            });
    m_widgets.insert(field.key, edit);
    return box;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionDialog::CreateTable() -> QWidget *
{
    auto *table = new QTableWidget(static_cast<int>(m_spec.tableRows.size()),
                                   static_cast<int>(m_spec.tableColumns.size()),
                                   this);
    table->setVerticalHeaderLabels(m_spec.tableRows);
    table->setHorizontalHeaderLabels(m_spec.tableColumns);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setMinimumHeight(qMin(320, 32 + 30 * static_cast<int>(m_spec.tableRows.size())));
    for (int row = 0; row < table->rowCount(); ++row)
    {
        for (int column = 0; column < table->columnCount(); ++column)
        {
            table->setItem(row, column, new QTableWidgetItem(QStringLiteral("0")));
        }
    }
    return table;
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionDialog::CurrentPiece() const -> quint32
{
    for (const VFunctionField &field : m_spec.fields)
    {
        if (field.type == VFieldType::Piece)
        {
            if (const auto *combo = qobject_cast<QComboBox *>(m_widgets.value(field.key)); combo != nullptr)
            {
                return combo->currentData().toUInt();
            }
        }
    }
    return NULL_ID;
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::FillCombo(QComboBox *combo, const VFunctionField &field) const
{
    const quint32 current = combo->currentData().toUInt();
    const QSignalBlocker blocker(combo);
    combo->clear();
    combo->addItem(field.optional ? tr("- geen -") : tr("- klik of kies -"), NULL_ID);

    QVector<QPair<QString, quint32>> items;
    if (field.type == VFieldType::Piece)
    {
        // The draft shows one pattern block, the details show all of them.
        const QVector<quint32> pieces = m_spec.details ? m_data->DataPieces()->keys().toVector()
                                                       : m_doc->GetActivePPPieces();
        for (const quint32 id : pieces)
        {
            if (m_data->DataPieces()->contains(id))
            {
                items.append({m_data->GetPiece(id).GetName(), id});
            }
        }
        if (items.size() == 1 && !field.optional)
        {
            combo->clear();
        }
    }
    else if (const quint32 piece = CurrentPiece(); field.type == VFieldType::Node)
    {
        if (piece != NULL_ID && m_data->DataPieces()->contains(piece))
        {
            const QVector<VPieceNode> nodes = m_data->GetPiece(piece).GetPath().GetNodes();
            for (const VPieceNode &node : nodes)
            {
                if (node.GetTypeTool() == Tool::NodePoint)
                {
                    combo->addItem(m_data->GetGObject(node.GetId())->name(), node.GetId());
                }
            }
        }
    }
    else if (field.type == VFieldType::InternalPath)
    {
        if (piece != NULL_ID && m_data->DataPieces()->contains(piece))
        {
            const QVector<quint32> paths = m_data->GetPiece(piece).GetInternalPaths();
            for (const quint32 path : paths)
            {
                combo->addItem(m_data->GetPiecePath(path).GetName(), path);
            }
        }
    }
    else
    {
        const auto *objects = m_data->CalculationGObjects();
        for (const auto &object : *objects)
        {
            if (object.second->getMode() == Draw::Calculation
                && ((field.type != VFieldType::Curve && IsPoint(object.second))
                    || (field.type != VFieldType::Point && IsCurve(object.second))))
            {
                items.append({object.second->ObjectName(), object.first});
            }
        }
    }

    std::sort(items.begin(),
              items.end(),
              [](const auto &a, const auto &b) { return QString::localeAwareCompare(a.first, b.first) < 0; });
    for (const auto &item : std::as_const(items))
    {
        combo->addItem(item.first, item.second);
    }
    Select(combo, current);
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::RefreshObjects()
{
    m_refreshing = true;
    for (const VFunctionField &field : std::as_const(m_spec.fields))
    {
        QWidget *widget = m_widgets.value(field.key);
        if (field.type == VFieldType::Objects)
        {
            auto *list = qobject_cast<QListWidget *>(widget);
            for (int i = list->count() - 1; i >= 0; --i)
            {
                // Objects can be gone after an undo.
                if (m_data->CalculationGObjects()->count(list->item(i)->data(Qt::UserRole).toUInt()) == 0)
                {
                    delete list->takeItem(i);
                }
            }
            auto *add = findChild<QComboBox *>(QStringLiteral("add_") + field.key);
            FillCombo(add, field);
            add->setItemText(0, tr("Toevoegen..."));
        }
        else if (field.type == VFieldType::Point || field.type == VFieldType::Curve || field.type == VFieldType::Piece
                 || field.type == VFieldType::Node || field.type == VFieldType::InternalPath)
        {
            FillCombo(qobject_cast<QComboBox *>(widget), field);
        }
    }
    m_refreshing = false;
    LoadTable();
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::FillNodes()
{
    for (const VFunctionField &field : std::as_const(m_spec.fields))
    {
        if (field.type == VFieldType::Node || field.type == VFieldType::InternalPath)
        {
            if (auto *combo = qobject_cast<QComboBox *>(m_widgets.value(field.key)); combo != nullptr)
            {
                FillCombo(combo, field);
            }
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::AddObject(QListWidget *list, quint32 id) const
{
    for (int i = 0; i < list->count(); ++i)
    {
        if (list->item(i)->data(Qt::UserRole).toUInt() == id)
        {
            // The second click takes the object back.
            delete list->takeItem(i);
            return;
        }
    }
    auto *item = new QListWidgetItem(m_data->GetGObject(id)->ObjectName(), list);
    item->setData(Qt::UserRole, id);
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::LoadTable()
{
    if (!m_spec.loadTable || m_refreshing)
    {
        return;
    }

    QTableWidget *table = nullptr;
    for (const VFunctionField &field : std::as_const(m_spec.fields))
    {
        if (field.type == VFieldType::Table)
        {
            table = qobject_cast<QTableWidget *>(m_widgets.value(field.key));
        }
    }
    if (table == nullptr)
    {
        return;
    }

    const QVector<QVector<qreal>> values = m_spec.loadTable(Values());
    for (int row = 0; row < table->rowCount() && row < values.size(); ++row)
    {
        for (int column = 0; column < table->columnCount() && column < values.at(row).size(); ++column)
        {
            table->item(row, column)
                ->setText(QString::number(static_cast<qreal>(qRound64(values.at(row).at(column) * 10000.0)) / 10000.0,
                                          'g',
                                          8));
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::Activate(int index)
{
    m_active = index;
    for (int i = 0; i < m_spec.fields.size(); ++i)
    {
        if (auto *label = findChild<QLabel *>(QStringLiteral("label_") + m_spec.fields.at(i).key); label != nullptr)
        {
            QFont font = label->font();
            font.setBold(i == index);
            label->setFont(font);
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::ActivateNext(int index)
{
    for (int i = index + 1; i < m_spec.fields.size(); ++i)
    {
        if (IsPicked(m_spec.fields.at(i).type))
        {
            Activate(i);
            return;
        }
    }

    // Start again with the first field, so a wrong click is easy to correct.
    for (int i = 0; i < m_spec.fields.size(); ++i)
    {
        if (IsPicked(m_spec.fields.at(i).type) && index != -1)
        {
            Activate(i);
            return;
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::ObjectChosen(quint32 id, SceneObject type)
{
    if (m_active < 0)
    {
        return;
    }

    const auto Accepts = [this, id, type](VFieldType field) -> bool
    {
        if (type == SceneObject::Detail)
        {
            return field == VFieldType::Piece;
        }
        try
        {
            const QSharedPointer<VGObject> object = m_data->GetGObject(id);
            if (object->getMode() == Draw::Modeling)
            {
                return field == VFieldType::Node && IsPoint(object);
            }
            return field == VFieldType::Objects || (field == VFieldType::Point && IsPoint(object))
                   || (field == VFieldType::Curve && IsCurve(object));
        }
        catch (const VExceptionBadId &)
        {
            return false;
        }
    };

    // Take the active field. Otherwise the next one that accepts this type of object.
    const int count = static_cast<int>(m_spec.fields.size());
    for (int step = 0; step < count; ++step)
    {
        const int index = (m_active + step) % count;
        const VFunctionField field = m_spec.fields.at(index);
        if (!Accepts(field.type))
        {
            continue;
        }

        QWidget *widget = m_widgets.value(field.key);
        if (auto *list = qobject_cast<QListWidget *>(widget); list != nullptr)
        {
            AddObject(list, id);
            Activate(index);
            return;
        }

        auto *combo = qobject_cast<QComboBox *>(widget);
        if (field.type == VFieldType::Node && combo->findData(id) == -1)
        {
            // A point of another piece: switch to that piece first.
            for (const VFunctionField &pieceField : std::as_const(m_spec.fields))
            {
                if (pieceField.type != VFieldType::Piece)
                {
                    continue;
                }
                const QVector<quint32> pieces = m_data->DataPieces()->keys().toVector();
                for (const quint32 piece : pieces)
                {
                    if (m_data->DataPieces()->contains(piece) && m_data->GetPiece(piece).GetPath().Contains(id))
                    {
                        Select(qobject_cast<QComboBox *>(m_widgets.value(pieceField.key)), piece);
                    }
                }
                break;
            }
        }
        Select(combo, id);
        ActivateNext(index);
        return;
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::EmptyPlaceClicked(QGraphicsItem *item)
{
    if (!m_spec.clickSetsXY || (item != nullptr && item->type() > QGraphicsItem::UserType))
    {
        return;
    }
    const auto *scene = qobject_cast<VMainGraphicsScene *>(sender());
    if (scene == nullptr)
    {
        return;
    }

    QPointF base;
    if (const auto *combo = qobject_cast<QComboBox *>(m_widgets.value(m_spec.xyBase)); combo != nullptr)
    {
        if (const quint32 id = combo->currentData().toUInt(); id != NULL_ID)
        {
            base = static_cast<QPointF>(*m_data->GeometricObject<VPointF>(id));
        }
    }

    const QPointF position = scene->getScenePos() - base;
    const auto SetValue = [this](const QString &key, qreal pixels)
    {
        if (auto *edit = qobject_cast<QLineEdit *>(m_widgets.value(key)); edit != nullptr)
        {
            const qreal value = VAbstractValApplication::VApp()->fromPixel(pixels);
            edit->setText(VTranslateVars::TryFormulaToUser(QString::number(value, 'f', 3), OsSeparator()));
        }
    };
    SetValue(QStringLiteral("x"), position.x());
    SetValue(QStringLiteral("y"), -position.y());
}

//---------------------------------------------------------------------------------------------------------------------
auto VFunctionDialog::Values() const -> VFunctionValues
{
    QHash<QString, QVariant> values;
    QHash<QString, QString> labels;
    for (const VFunctionField &field : m_spec.fields)
    {
        labels.insert(field.key, field.label);
        QWidget *widget = m_widgets.value(field.key);
        if (const auto *check = qobject_cast<QCheckBox *>(widget); check != nullptr)
        {
            values.insert(field.key, check->isChecked());
        }
        else if (const auto *edit = qobject_cast<QLineEdit *>(widget); edit != nullptr)
        {
            values.insert(field.key, edit->text());
        }
        else if (const auto *combo = qobject_cast<QComboBox *>(widget); combo != nullptr)
        {
            if (field.type == VFieldType::Choice)
            {
                values.insert(field.key, combo->currentIndex());
                continue;
            }
            // Text typed in the combo box counts when it is the name of an object.
            const int index = combo->findText(combo->currentText());
            values.insert(field.key, index == -1 ? QVariant(NULL_ID) : combo->itemData(index));
            if (index != -1 && combo->itemText(combo->currentIndex()) == combo->currentText())
            {
                values.insert(field.key, combo->currentData());
            }
        }
        else if (const auto *list = qobject_cast<QListWidget *>(widget); list != nullptr)
        {
            QVariantList ids;
            for (int i = 0; i < list->count(); ++i)
            {
                ids.append(list->item(i)->data(Qt::UserRole));
            }
            values.insert(field.key, ids);
        }
        else if (const auto *table = qobject_cast<QTableWidget *>(widget); table != nullptr)
        {
            QVariantList rows;
            for (int row = 0; row < table->rowCount(); ++row)
            {
                QVariantList cells;
                for (int column = 0; column < table->columnCount(); ++column)
                {
                    cells.append(table->item(row, column)->text());
                }
                rows.append(QVariant(cells));
            }
            values.insert(field.key, rows);
        }
    }
    return {values, labels, m_data};
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::ShowResult(const QString &text, bool error)
{
    m_result->setText(text);
    m_result->setVisible(!text.isEmpty());
    QPalette palette = this->palette();
    if (error)
    {
        palette.setColor(QPalette::WindowText, QColor(190, 30, 30));
    }
    m_result->setPalette(palette);
}

//---------------------------------------------------------------------------------------------------------------------
void VFunctionDialog::Apply()
{
    // A queued reparse can delete this dialog while the edit runs.
    const QPointer<VFunctionDialog> guard(this);
    QString text;
    bool error = true;
    try
    {
        const VFunctionValues values = Values();
        for (const VFunctionField &field : std::as_const(m_spec.fields))
        {
            if (field.type != VFieldType::Formula && field.type != VFieldType::PlainFormula)
            {
                continue;
            }
            if (values.Text(field.key).trimmed().isEmpty())
            {
                if (field.optional)
                {
                    continue;
                }
                throw VException(tr("Vul een waarde in bij: %1.").arg(field.label));
            }

            // A wrong formula in the file disables the whole window. Find it here.
            const qreal number = values.Number(field.key);
            if (qIsNaN(number) || qIsInf(number))
            {
                throw VException(tr("De formule bij %1 heeft geen geldige uitkomst.").arg(field.label));
            }

            if (field.type == VFieldType::PlainFormula)
            {
                const qmu::QmuTokenParser parser(values.Formula(field.key), false, false);
                const QMap<vsizetype, QString> tokens = parser.GetTokens();
                for (const QString &token : tokens)
                {
                    const auto *variable = m_data->DataVariables()->find(token);
                    if (variable != nullptr && (*variable)->GetType() != VarType::Measurement
                        && (*variable)->GetType() != VarType::Increment)
                    {
                        throw VException(
                            tr("Gebruik bij %1 alleen getallen, maten en variabelen. %2 hangt van de tekening af.")
                                .arg(field.label, token));
                    }
                }
            }
        }
        text = m_spec.apply(values);
        error = false;
    }
    catch (const qmu::QmuParserError &e)
    {
        text = tr("Fout in de formule: %1").arg(e.GetMsg());
    }
    catch (const VException &e)
    {
        text = e.ErrorMessage();
    }

    if (!guard.isNull())
    {
        ShowResult(text, error);
        if (!error)
        {
            ActivateNext(-1);
        }
    }
}

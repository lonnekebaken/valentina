/************************************************************************
 **
 **  @file   vfunctiondialog.h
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
#ifndef VFUNCTIONDIALOG_H
#define VFUNCTIONDIALOG_H

#include <QDialog>
#include <QHash>
#include <QPointF>
#include <QStringList>
#include <QVariant>
#include <QVector>
#include <functional>

#include "../vmisc/def.h"

class QComboBox;
class QFormLayout;
class QGraphicsItem;
class QLabel;
class QListWidget;
class QTableWidget;
class VContainer;
class VMainGraphicsScene;
class VPattern;

enum class VFieldType : quint8
{
    Point,
    Curve,
    Objects, // points and curves
    Piece,
    Node, // a point of the contour of the piece
    InternalPath,
    Formula,
    PlainFormula, // a formula without drawing variables
    Text,
    File,
    Choice,
    Check,
    Table
};

struct VFunctionField
{
    QString key{};
    QString label{};
    VFieldType type{VFieldType::Point};
    QVariant value{};
    QStringList options{};
    bool optional{false};
};

/** @brief The VFunctionValues class gives checked input. It throws VException when the input is missing or wrong. */
class VFunctionValues
{
public:
    VFunctionValues(QHash<QString, QVariant> values, QHash<QString, QString> labels, const VContainer *data);
    ~VFunctionValues() = default;

    auto Id(const QString &key) const -> quint32;
    auto OptionalId(const QString &key) const -> quint32;
    auto Ids(const QString &key) const -> QVector<quint32>;
    auto Formula(const QString &key) const -> QString;
    auto Number(const QString &key) const -> qreal;
    auto Text(const QString &key) const -> QString;
    auto Choice(const QString &key) const -> int;
    auto Check(const QString &key) const -> bool;
    auto Table(const QString &key) const -> QVector<QVector<qreal>>;

private:
    Q_DISABLE_COPY_MOVE(VFunctionValues) // NOLINT
    QHash<QString, QVariant> m_values;
    QHash<QString, QString> m_labels;
    const VContainer *m_data;
};

struct VFunctionSpec
{
    QString title{};
    QString help{};
    QVector<VFunctionField> fields{};
    /** @brief Does the work. A returned text is shown in the dialog as the result. */
    std::function<QString(const VFunctionValues &)> apply{};
    bool clickSetsXY{false}; // a click on an empty place fills the fields "x" and "y"
    QString xyBase{};        // the click is relative to the point in this field
    QStringList tableRows{};
    QStringList tableColumns{};
    std::function<QVector<QVector<qreal>>(const VFunctionValues &)> loadTable{};
    QString tableSource{}; // the table is loaded again when this field changes
    bool details{false};   // works in the details mode
};

/** @brief The VFunctionDialog class is a form that is filled in by clicking objects in the drawing. */
class VFunctionDialog : public QDialog
{
    Q_OBJECT // NOLINT

public:
    VFunctionDialog(VFunctionSpec spec, VPattern *doc, const VContainer *data, QWidget *parent = nullptr);
    ~VFunctionDialog() override = default;

    void ConnectScene(VMainGraphicsScene *scene);
    auto Spec() const -> const VFunctionSpec & { return m_spec; }

public slots:
    void RefreshObjects();
    void ObjectChosen(quint32 id, SceneObject type);

private slots:
    void EmptyPlaceClicked(QGraphicsItem *item);
    void Apply();

private:
    Q_DISABLE_COPY_MOVE(VFunctionDialog) // NOLINT

    VFunctionSpec m_spec;
    VPattern *m_doc;
    const VContainer *m_data;
    QHash<QString, QWidget *> m_widgets{};
    QLabel *m_result{nullptr};
    int m_active{-1};
    bool m_refreshing{false};

    void AddField(QFormLayout *form, const VFunctionField &field);
    auto CreateObjects(const VFunctionField &field) -> QWidget *;
    auto CreateFile(const VFunctionField &field) -> QWidget *;
    auto CreateTable() -> QWidget *;
    void FillCombo(QComboBox *combo, const VFunctionField &field) const;
    void FillNodes();
    void AddObject(QListWidget *list, quint32 id) const;
    void LoadTable();
    void Activate(int index);
    void ActivateNext(int index);
    auto Field(const QString &key) const -> int;
    auto Values() const -> VFunctionValues;
    auto CurrentPiece() const -> quint32;
    void ShowResult(const QString &text, bool error);
};

#endif // VFUNCTIONDIALOG_H

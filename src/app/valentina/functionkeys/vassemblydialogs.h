/************************************************************************
 **
 **  @file   vassemblydialogs.h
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
#ifndef VASSEMBLYDIALOGS_H
#define VASSEMBLYDIALOGS_H

#include <functional>
#include <QDialog>
#include <QLineF>
#include <QPointF>
#include <QStringList>
#include <QVector>

#include "../vmisc/def.h"

class QCheckBox;
class QComboBox;
class QGraphicsPathItem;
class QGraphicsView;
class QLabel;
class QSlider;
class QTableWidget;
class VContainer;
class VMainGraphicsScene;
class VPattern;

/** @brief Gives the contour between two nodes, in pixels. */
class VSeam
{
public:
    static auto Points(const VContainer *data, quint32 piece, quint32 from, quint32 to, bool backwards)
        -> QVector<QPointF>;
    static auto Length(const QVector<QPointF> &points) -> qreal;
    /** @brief Position and direction at a distance along the seam. */
    static auto At(const QVector<QPointF> &points, qreal distance) -> QLineF;
    static void FillPieces(QComboBox *combo, const VPattern *doc, const VContainer *data);
    static void FillNodes(QComboBox *combo, const VContainer *data, quint32 piece);
};

using VSizeVisitor = std::function<void(int)>;
/** @brief Calls the visitor for every size. Returns the names of the sizes. */
using VSizeWalker = std::function<QStringList(const VSizeVisitor &)>;

/** @brief The VSeamTableDialog class adds up seams per size and compares two groups of seams. */
class VSeamTableDialog : public QDialog
{
    Q_OBJECT // NOLINT

public:
    VSeamTableDialog(bool compare,
                     VPattern *doc,
                     const VContainer *data,
                     VSizeWalker walker,
                     int baseSize,
                     QWidget *parent = nullptr);
    ~VSeamTableDialog() override = default;

public slots:
    void ObjectChosen(quint32 id, SceneObject type);
    void Calculate();

private:
    Q_DISABLE_COPY_MOVE(VSeamTableDialog) // NOLINT

    struct Seam
    {
        quint32 piece{0};
        quint32 from{0};
        quint32 to{0};
        bool backwards{false};
        int group{0};
        QString name{};
    };

    bool m_compare;
    VPattern *m_doc;
    const VContainer *m_data;
    VSizeWalker m_walker;
    int m_baseSize;
    QVector<Seam> m_seams{};
    QComboBox *m_piece{nullptr};
    QComboBox *m_from{nullptr};
    QComboBox *m_to{nullptr};
    QComboBox *m_group{nullptr};
    QCheckBox *m_backwards{nullptr};
    QTableWidget *m_table{nullptr};
    bool m_pickTo{false};

    void AddSeam();
};

/** @brief The VAssembleDialog class shows two pieces against each other. It does not change the pattern. */
class VAssembleDialog : public QDialog
{
    Q_OBJECT // NOLINT

public:
    VAssembleDialog(bool walk, VPattern *doc, const VContainer *data, QWidget *parent = nullptr);
    ~VAssembleDialog() override = default;

protected:
    void showEvent(QShowEvent *event) override;

private:
    Q_DISABLE_COPY_MOVE(VAssembleDialog) // NOLINT

    struct Side
    {
        QComboBox *piece{nullptr};
        QComboBox *from{nullptr};
        QComboBox *to{nullptr};
        QCheckBox *backwards{nullptr};
    };

    bool m_walk;
    const VContainer *m_data;
    Side m_sides[2]{}; // NOLINT
    QCheckBox *m_mirror{nullptr};
    QSlider *m_slider{nullptr};
    QLabel *m_info{nullptr};
    QGraphicsView *m_view{nullptr};

    void Update(bool fit);
};

/** @brief The VVariantDialog class lists the pieces for production. */
class VVariantDialog : public QDialog
{
    Q_OBJECT // NOLINT

public:
    VVariantDialog(VPattern *doc, const VContainer *data, QWidget *parent = nullptr);
    ~VVariantDialog() override = default;

private:
    Q_DISABLE_COPY_MOVE(VVariantDialog) // NOLINT

    VPattern *m_doc;
    const VContainer *m_data;
    QTableWidget *m_table{nullptr};

    void Save();
};

/** @brief The VCorrespondenceDialog class selects the sizes that use a piece. */
class VCorrespondenceDialog : public QDialog
{
    Q_OBJECT // NOLINT

public:
    VCorrespondenceDialog(const QStringList &sizes,
                          const QHash<quint32, QStringList> &current,
                          const QVector<QPair<quint32, QString>> &pieces,
                          QWidget *parent = nullptr);
    ~VCorrespondenceDialog() override = default;

    /** @brief Only the pieces that are not used in every size. */
    auto Result() const -> QHash<quint32, QStringList>;

private:
    Q_DISABLE_COPY_MOVE(VCorrespondenceDialog) // NOLINT

    QStringList m_sizes;
    QTableWidget *m_table{nullptr};
};

/** @brief Writes a table to a CSV file that the user selects. */
void ExportTable(const QTableWidget *table, const QString &name, QWidget *parent);

#endif // VASSEMBLYDIALOGS_H

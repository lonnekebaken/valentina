/************************************************************************
 **
 **  @file   vcontouredit.h
 **  @date   January 2, 2027
 **
 **  @brief  Builds derived pieces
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
#ifndef VCONTOUREDIT_H
#define VCONTOUREDIT_H

#include <QDomElement>
#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QVector>

class VPatternEdit;
class VPattern;
class VContainer;

/** @brief One object of a contour. */
struct VContourItem
{
    quint32 object{0}; // id of the drawing object
    bool curve{false};
    bool reverse{false};
    quint32 model{0};    // id of the node, 0 for a new one
    QDomElement node{};  // tag with the seam and notch settings, null for a new one
    bool notch{false};   // ask for a notch on a new node
    QString modelType{}; // type of the modeling object when the new curve is of another type
    bool fresh{false};   // not in the old contour
    // Seam allowance formulas that replace the ones in the node. Empty for a new point: take over from its neighbours.
    QString before{};
    QString after{};

    auto With(quint32 newObject) const -> VContourItem;
};

using VContourItems = QVector<VContourItem>;

struct VContourPath
{
    QString name{};
    QString penStyle{QStringLiteral("dashLine")};
    bool cut{false};
    VContourItems items{};
};

/**
 * @brief The VContourEdit class reads a contour as drawing objects and writes new pieces.
 *
 * All new points are made with tools. A derived piece therefore keeps following the measurements and the grading.
 */
class VContourEdit
{
public:
    VContourEdit(VPatternEdit &edit, VPattern *doc, const VContainer *data, quint32 piece);
    ~VContourEdit() = default;

    auto Items() const -> const VContourItems & { return m_items; }
    auto Paths() const -> const QVector<VContourPath> & { return m_paths; }

    auto IndexOf(quint32 node) const -> int;
    auto Position(quint32 object) const -> QPointF;
    auto Name(quint32 object) const -> QString;

    /** @brief Items from index first to index last, in the direction of the contour. */
    auto Range(int first, int last) const -> VContourItems;
    /** @brief All items with new points on the edge next to an item. A curve there is used on both sides of them. */
    auto Inserted(int index, bool forward, const VContourItems &points) const -> VContourItems;
    static auto Objects(const VContourItems &items, const QVector<VContourPath> &paths = {}) -> QVector<quint32>;
    static auto Mapped(const VContourItems &items, const QHash<quint32, quint32> &ids) -> VContourItems;
    static auto Mapped(const QVector<VContourPath> &paths, const QHash<quint32, quint32> &ids) -> QVector<VContourPath>;
    static auto Reversed(const VContourItems &items) -> VContourItems;
    static auto NewPoint(quint32 object, bool notch = false) -> VContourItem;
    /** @brief Seam allowance of a point for the edge before or after it. */
    static auto Seam(const VContourItem &item, bool before) -> QString;

    /** @brief Seam allowance of the edge next to a point that runs most across a direction. */
    auto CrossSeam(int index, qreal angle) const -> QString;

    /** @brief Polygon of drawing coordinates in pixels. */
    auto Polygon(const VContourItems &items) const -> QVector<QPointF>;
    auto PathsInside(const QVector<QPointF> &polygon) const -> QVector<VContourPath>;
    static auto Center(const QVector<QPointF> &polygon) -> QPointF;

    /** @brief New point on the edge next to an item, at a distance along the edge. */
    auto EdgePoint(int index, bool forward, const QString &distance, qreal value) const -> quint32;

    /**
     * @brief Point where the edge next to the item ends up when the paper is folded.
     * @param index item on the fold line.
     * @param forward use the edge after the item instead of the one before it.
     * @param axis formula with the angle of the fold line.
     * @param axisAngle the value of it.
     * @param distance distance from the fold line.
     * @param side +1 or -1: the side of the fold line (axis angle + 90 or - 90) where the contour lies.
     * @param shift formula of the distance from the contour to the new point. Empty: stay on the contour.
     * @param back move towards the fold line (and over it) or away from it.
     */
    auto FoldedPoint(int index,
                     bool forward,
                     const QString &axis,
                     qreal axisAngle,
                     const QString &distance,
                     qreal value,
                     int side,
                     const QString &shift,
                     bool back = true) const -> quint32;

    /** @brief Writes a new piece with the settings of this one. */
    auto CreatePiece(const QString &name, const VContourItems &items, const QVector<VContourPath> &paths) -> quint32;
    /** @brief Replaces the contour of this piece. */
    void ReplaceContour(const VContourItems &items, const QVector<VContourPath> &extraPaths = {});
    void SetInLayout(bool inLayout);

private:
    Q_DISABLE_COPY_MOVE(VContourEdit) // NOLINT
    VPatternEdit &m_edit;
    VPattern *m_doc;
    const VContainer *m_data;
    QDomElement m_detail{};
    VContourItems m_items{};
    QVector<VContourPath> m_paths{};
    mutable QHash<quint32, qreal> m_places{}; // new points on an edge: part of the edge before them

    auto ReadItems(const QDomElement &nodes) const -> VContourItems;
    auto FindDetail(quint32 id) const -> QDomElement;
    auto FindModel(quint32 id) const -> QDomElement;
    auto WriteModel(const VContourItem &item) const -> quint32;
    qreal m_right{0}; // where the pieces end, in pixels

    auto IsParsed(quint32 object) const -> bool;
    auto Started(const VContourItems &items) const -> VContourItems;
    void PlaceLabels(QDomElement &detail, const QRectF &area) const;
    void FillSeams(VContourItems &items) const;
    auto WriteNodes(const VContourItems &items, bool reuse) const -> QDomElement;
    auto WritePath(const VContourPath &path) const -> quint32;
};

#endif // VCONTOUREDIT_H

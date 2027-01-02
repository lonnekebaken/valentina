/************************************************************************
 **
 **  @file   vtoolparallelcurve.h
 **  @author Roman Telezhynskyi <dismine(at)gmail.com>
 **  @date   29 11, 2025
 **
 **  @brief
 **  @copyright
 **  This source code is part of the Valentina project, a pattern making
 **  program, whose allow create and modeling patterns of clothing.
 **  Copyright (C) 2025 Valentina project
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
#ifndef VTOOLPARALLELCURVE_H
#define VTOOLPARALLELCURVE_H

#include "vtoolabstractcurve.h"

class VFormula;
template<class T>
class QSharedPointer;

struct VToolParallelCurveInitData : VToolAbstractCurveInitData
{
    quint32 originCurveId{NULL_ID}; // NOLINT(misc-non-private-member-variables-in-classes)
    QString formulaWidth{'0'};      // NOLINT(misc-non-private-member-variables-in-classes)
    QString name{};                 // NOLINT(misc-non-private-member-variables-in-classes)
    qreal extendStart{0};           // NOLINT(misc-non-private-member-variables-in-classes)
    qreal extendEnd{0};             // NOLINT(misc-non-private-member-variables-in-classes)
    bool extendCurved{false};       // NOLINT(misc-non-private-member-variables-in-classes)
};

class VToolParallelCurve : public VToolAbstractOffsetCurve
{
    Q_OBJECT // NOLINT

public:
    ~VToolParallelCurve() override = default;
    void SetDialog() override;
    static auto Create(const QPointer<DialogTool> &dialog,
                       VMainGraphicsScene *scene,
                       VAbstractPattern *doc,
                       VContainer *data) -> VToolParallelCurve *;
    static auto Create(VToolParallelCurveInitData &initData) -> VToolParallelCurve *;
    static const QString ToolType;
    auto type() const -> int override { return Type; }
    enum
    {
        Type = UserType + static_cast<int>(Tool::ParallelCurve)
    };

    auto GetFormulaWidth() const -> VFormula;
    void SetFormulaWidth(const VFormula &value);

    void ShowVisualization(bool show) override;

    /**
     * @brief AddCurveActions adds the actions of parallel curves to the menu of a point that lies on them. The curve
     * pieces of such a point cover the parallel curve, so without this its own menu would be out of reach.
     */
    static void AddCurveActions(const QVector<quint32> &curveIds, QMenu &menu);
    static auto HandleCurveAction(const QAction *action) -> bool;

protected slots:
    void ShowContextMenu(QGraphicsSceneContextMenuEvent *event, quint32 id = NULL_ID) override;

protected:
    void AddExtraActions(QMenu &menu) override;
    auto HandleExtraAction(const QAction *action) -> bool override;
    void SaveDialog(QDomElement &domElement) override;
    void SaveOptions(QDomElement &tag, QSharedPointer<VGObject> &obj) override;
    void SetVisualization() override;
    void ReadToolAttributes(const QDomElement &domElement) override;
    void ApplyToolOptions(const QDomElement &oldDomElement, const QDomElement &newDomElement) override;

private:
    Q_DISABLE_COPY_MOVE(VToolParallelCurve) // NOLINT

    QString m_formulaWidth;
    qreal m_extendStart{0};
    qreal m_extendEnd{0};
    bool m_extendCurved{false};

    static void CreateEndPoints(quint32 curveId, VMainGraphicsScene *scene, VAbstractPattern *doc, VContainer *data);
    void AddCrossActions(QMenu &menu);
    void CreateLineCrossing(quint32 p1Id, quint32 p2Id);
    void CreateCurveCrossing(quint32 curveId);
    auto LatestBlockData() const -> const VContainer *;

    explicit VToolParallelCurve(const VToolParallelCurveInitData &initData, QGraphicsItem *parent = nullptr);

    auto GatherToolChanges() const -> ToolChanges;
};

#endif // VTOOLPARALLELCURVE_H

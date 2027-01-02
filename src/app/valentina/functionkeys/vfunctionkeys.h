/************************************************************************
 **
 **  @file   vfunctionkeys.h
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
#ifndef VFUNCTIONKEYS_H
#define VFUNCTIONKEYS_H

#include <functional>
#include <QGraphicsObject>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QPainterPath>
#include <QPointer>
#include <QSet>
#include <QVector>

#include "../vmisc/def.h"
#include "vcontouredit.h"
#include "vevolution.h"
#include "vfunctiondialog.h"

class QAction;
class QComboBox;
class QMainWindow;
class QTabWidget;
class QToolBar;
class VContainer;
class VMainGraphicsScene;
class VPattern;
class VPatternEdit;
class VPiece;
struct VSplineNode;

/** @brief What the function keys need from the main window. */
struct VFunctionKeysHost
{
    QMainWindow *window{nullptr};
    VPattern *doc{nullptr};
    VContainer *data{nullptr};
    VMainGraphicsScene *sceneDraw{nullptr};
    VMainGraphicsScene *sceneDetails{nullptr};
    /** @brief Parses the whole file. Returns false and a text when that fails. */
    std::function<bool(QString &)> parse{};
    /** @brief Shows the draft (false) or the details (true) and selects the arrow tool. */
    std::function<void(bool)> prepare{};
    /** @brief Makes a pattern block active. An empty name means the last one, which knows all pieces. */
    std::function<void(const QString &)> activate{};
    // Sizes of a multisize measurement file
    std::function<QStringList()> dimensionSizes{};
    std::function<int()> dimensionIndex{};
    std::function<void(int)> setDimension{};
    /** @brief Existing actions of the main window. */
    QHash<QString, QAction *> actions{};
};

/** @brief Contours of all sizes on top of each other. */
class VNestItem final : public QGraphicsObject
{
    Q_OBJECT // NOLINT

public:
    struct Contour
    {
        QPainterPath path{};
        QColor color{};
        bool base{false};
    };

    explicit VNestItem(QVector<Contour> contours);

    auto boundingRect() const -> QRectF override { return m_rect; }
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

private:
    Q_DISABLE_COPY_MOVE(VNestItem) // NOLINT
    QVector<Contour> m_contours;
    QRectF m_rect{};
};

class VFunctionKeys : public QObject
{
    Q_OBJECT // NOLINT

public:
    explicit VFunctionKeys(VFunctionKeysHost host);
    ~VFunctionKeys() override = default;

    void SetEnabled(bool enabled);

public slots:
    /** @brief Call after every full parse. The scenes are new then. */
    void PatternParsed();
    void ShowNest(bool show);

private:
    Q_DISABLE_COPY_MOVE(VFunctionKeys) // NOLINT

    using Values = VFunctionValues;
    using Growth = QHash<quint32, QVector<QPointF>>; // per size, pattern units, y up, relative to the base size

    VFunctionKeysHost m_host;
    QToolBar *m_bar{nullptr};
    QTabWidget *m_tabs{nullptr};
    QComboBox *m_size{nullptr};
    QPointer<QDialog> m_dialog{};
    QSet<quint32> m_pins{};
    QVector<QPointer<VNestItem>> m_nest{};
    bool m_showNest{false};
    bool m_busy{false};

    // Bar
    void AddTab(const QString &name);
    void AddTool(const QString &name, const QString &toolTip, const std::function<void()> &run);
    void AddExisting(const QString &name, const QString &toolTip, const QString &action);
    void AddForm(const QString &name, const QString &toolTip, const std::function<VFunctionSpec()> &spec);
    void CreateF1();
    void CreateF2();
    void CreateF3();
    void CreateF4();
    void CreateF5();
    void CreateF6();
    void CreateF7();
    void CreateF8();
    void ShowForm(VFunctionSpec spec);
    void ShowDialog(QDialog *dialog);
    auto BlockOfPiece(quint32 piece) const -> QString;
    void RefreshSizes();

    // Editing
    void Edit(const QString &text, const std::function<void(VPatternEdit &)> &change);
    void Parse();
    void EditPiece(quint32 id, const QString &text, const std::function<void(VPiece &)> &change);
    auto DocumentOrder(const VPatternEdit &edit) const -> QVector<quint32>;
    auto PointsOf(const VPatternEdit &edit, const QVector<quint32> &objects) const -> QVector<quint32>;
    auto ObjectsOfPiece(VPatternEdit &edit, quint32 piece) const -> QVector<quint32>;
    auto Selection(VPatternEdit &edit, const Values &values) const -> QVector<quint32>;
    void PlacePoints(VPatternEdit &edit, const QHash<quint32, QPointF> &targets);
    void CopyLines(VPatternEdit &edit, const QHash<quint32, quint32> &ids) const;
    auto PinnedPositions() const -> QHash<quint32, QPointF>;
    auto Position(quint32 id) const -> QPointF;
    auto Name(quint32 id) const -> QString;
    auto ToUnit(qreal pixels) const -> qreal;
    auto LineVariable(VPatternEdit &edit, quint32 p1, quint32 p2) const -> QString;
    auto AngleVariable(VPatternEdit &edit, quint32 p1, quint32 p2) const -> QString;
    auto CurveNodes(VPatternEdit &edit, quint32 curve) const -> QVector<VSplineNode>;
    static auto PointField(const QString &key, const QString &label, bool optional = false) -> VFunctionField;
    static auto FormulaField(const QString &key, const QString &label, const QString &value, bool optional = false)
        -> VFunctionField;
    static auto ObjectsField() -> VFunctionField;
    static auto WholePieceField() -> VFunctionField;
    static auto PieceField() -> VFunctionField;
    static auto NodeField(const QString &key, const QString &label, bool optional = false) -> VFunctionField;
    static auto NameField(const QString &value) -> VFunctionField;
    static auto OriginalField() -> VFunctionField;

    // Forms
    auto AddPointSpec() -> VFunctionSpec;
    auto RelativePointSpec() -> VFunctionSpec;
    auto DevelopedSpec() -> VFunctionSpec;
    auto DivisionSpec() -> VFunctionSpec;
    auto ParallelSpec() -> VFunctionSpec;
    auto PerpendicularSpec() -> VFunctionSpec;
    auto DuplicateSpec() -> VFunctionSpec;
    auto DigitSpec() -> VFunctionSpec;
    auto NotchSpec() -> VFunctionSpec;
    auto NotchOrientationSpec() -> VFunctionSpec;
    auto RectangleSpec() -> VFunctionSpec;
    auto CircleSpec() -> VFunctionSpec;
    auto RotationSpec(bool twoPoints) -> VFunctionSpec;
    auto SymmetrySpec() -> VFunctionSpec;
    auto AxisSpec() -> VFunctionSpec;
    auto MoveSpec() -> VFunctionSpec;
    auto ReshapeSpec() -> VFunctionSpec;
    auto PinSpec() -> VFunctionSpec;
    auto StretchSpec() -> VFunctionSpec;
    auto MergeSpec() -> VFunctionSpec;
    auto SectionSpec() -> VFunctionSpec;
    auto AdjustSpec() -> VFunctionSpec;
    auto DeletionSpec() -> VFunctionSpec;
    auto HandleSpec() -> VFunctionSpec;
    auto SeamSpec() -> VFunctionSpec;
    auto CornerSpec() -> VFunctionSpec;
    auto GrainLineSpec() -> VFunctionSpec;
    auto CutPieceSpec() -> VFunctionSpec;
    auto ExchangeSpec() -> VFunctionSpec;
    auto TextSpec() -> VFunctionSpec;
    auto SymmetrizedSpec() -> VFunctionSpec;
    auto DartSpec() -> VFunctionSpec;
    auto PleatSpec() -> VFunctionSpec;
    auto SlashSpec() -> VFunctionSpec;
    auto FoldSpec() -> VFunctionSpec;
    auto ControlSpec() -> VFunctionSpec;
    auto CopyGradingSpec(bool x, bool y) -> VFunctionSpec;
    auto ProportionalSpec() -> VFunctionSpec;
    auto ReportGradingSpec() -> VFunctionSpec;
    auto GradeOrientationSpec() -> VFunctionSpec;
    auto ImportSizesSpec() -> VFunctionSpec;
    auto BasicSizeSpec() -> VFunctionSpec;
    auto ChangeSizesSpec() -> VFunctionSpec;
    auto ShrinkageSpec() -> VFunctionSpec;
    auto LengthSpec() -> VFunctionSpec;
    auto AngleAreaSpec() -> VFunctionSpec;

    void CreateDart(const Values &values);
    void CapDart(const Values &values);
    void PivotDart(const Values &values, bool close);
    /** @brief Parts of a contour on both sides of a line. */
    struct Parts
    {
        VContourItems first{};  // from A to B
        VContourItems second{}; // from B to A
        QString axis{};         // formula with the angle of A - B
        qreal axisAngle{0};
        int side{1}; // the second part lies at the axis angle + 90 (1) or - 90 (-1)
    };
    auto SplitContour(VPatternEdit &edit, const VContourEdit &contour, int a, int b) const -> Parts;
    static void CheckDartLegs(const VContourEdit &contour, int a, int b);
    static auto DartApex(const VContourEdit &contour, quint32 node) -> int;
    static void CheckSplit(const VContourEdit &contour, int a, int b);
    void CreatePleat(VPatternEdit &edit, const Values &values);
    void ShrinkPiece(VPatternEdit &edit, const Values &values);

    // Sizes
    auto Evolution() const -> VEvolution;
    auto RequireEvolution() const -> VEvolution;
    auto SizeNames() const -> QStringList;
    auto CurrentSize() const -> int;
    auto BaseSize() const -> int;
    void SwitchSize(int index);
    void SelectSize(int index);
    auto WalkSizes(const std::function<void(int)> &visitor) -> QStringList;
    auto MeasureGrowth(const QVector<quint32> &points) -> Growth;
    void SetGrowth(VPatternEdit &edit, const Growth &targets);
    void ReplaceEvolution(VPatternEdit &edit,
                          const VEvolution &evolution,
                          const std::function<QVector<qreal>(const QVector<qreal> &)> &convert);
    auto Correspondence() const -> QHash<quint32, QStringList>;
    void EditCorrespondence();
    auto ApplyCorrespondence() -> bool;
    void RefreshNest();
    void ClearNest();
};

#endif // VFUNCTIONKEYS_H

/************************************************************************
 **
 **  @file   vtoolparallelcurve.cpp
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
#include "vtoolparallelcurve.h"

#include "../../../dialogs/dialogtoolbox.h"
#include "../../../dialogs/tools/dialogparallelcurve.h"
#include "../../vabstracttool.h"
#include "../toolpoint/toolsinglepoint/toolcut/vtoolcutsplinepath.h"
#include "../toolpoint/toolsinglepoint/toollinepoint/vtoolcurveintersectaxis.h"
#include "../toolpoint/toolsinglepoint/vtoolpointofintersectioncurves.h"
#include "../../../visualization/path/vistoolparallelcurve.h"
#include "../ifc/xml/vpatternblockmapper.h"
#include "../ifc/xml/vpatternconverter.h"
#include "../ifc/xml/vpatterngraph.h"
#include "../ifc/xml/vtoolrecord.h"
#include "../vgeometry/vabstractcurve.h"
#include "../vgeometry/vsplinepath.h"
#include "../vpatterndb/variables/vlinelength.h"
#include "../vpatterndb/vformula.h"
#include "ifcdef.h"

#include <QMenu>

#if QT_VERSION < QT_VERSION_CHECK(6, 4, 0)
#include "../vmisc/compatibility.h"
#endif

using namespace Qt::Literals::StringLiterals;

const QString VToolParallelCurve::ToolType = QStringLiteral("parallelCurve");

namespace
{
const QString attrExtendStart = QStringLiteral("extendStart");
const QString attrExtendEnd = QStringLiteral("extendEnd");
const QString attrExtendCurved = QStringLiteral("extendCurved");
const QString actionLineCrossing = QStringLiteral("parallelCurveLineCrossing");
const QString actionCurveCrossing = QStringLiteral("parallelCurveCurveCrossing");
const QString actionOptions = QStringLiteral("parallelCurveOptions");

auto ParallelCurveTool(quint32 id) -> VToolParallelCurve *
{
    try
    {
        return qobject_cast<VToolParallelCurve *>(VAbstractPattern::getTool(id));
    }
    catch (const VExceptionBadId &)
    {
        return nullptr;
    }
}
} // namespace

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::SetDialog()
{
    SCASSERT(not m_dialog.isNull())
    const QPointer<DialogParallelCurve> dialogTool = qobject_cast<DialogParallelCurve *>(m_dialog);
    SCASSERT(not dialogTool.isNull())
    const QSharedPointer<VSplinePath> splPath = VAbstractTool::data.GeometricObject<VSplinePath>(m_id);
    dialogTool->CheckDependencyTreeComplete();
    dialogTool->SetOriginCurveId(OriginCurveId());
    dialogTool->SetFormulaWidth(m_formulaWidth);
    dialogTool->SetExtension(m_extendStart, m_extendEnd, m_extendCurved);
    dialogTool->SetPenStyle(splPath->GetPenStyle());
    dialogTool->SetColor(splPath->GetColor());
    dialogTool->SetApproximationScale(splPath->GetApproximationScale());
    dialogTool->SetName(GetName());
    dialogTool->SetAliasSuffix(splPath->GetAliasSuffix());
    dialogTool->SetNotes(m_notes);
}

//---------------------------------------------------------------------------------------------------------------------
auto VToolParallelCurve::Create(const QPointer<DialogTool> &dialog,
                                VMainGraphicsScene *scene,
                                VAbstractPattern *doc,
                                VContainer *data) -> VToolParallelCurve *
{
    SCASSERT(not dialog.isNull())
    const QPointer<DialogParallelCurve> dialogTool = qobject_cast<DialogParallelCurve *>(dialog);
    SCASSERT(not dialogTool.isNull())

    VToolParallelCurveInitData initData;
    initData.originCurveId = dialogTool->GetOriginCurveId();
    initData.formulaWidth = dialogTool->GetFormulaWidth();
    initData.extendStart = dialogTool->GetExtendStart();
    initData.extendEnd = dialogTool->GetExtendEnd();
    initData.extendCurved = dialogTool->IsExtendCurved();
    initData.name = dialogTool->GetName();
    initData.color = dialogTool->GetColor();
    initData.penStyle = dialogTool->GetPenStyle();
    initData.approximationScale = dialogTool->GetApproximationScale();
    initData.scene = scene;
    initData.doc = doc;
    initData.data = data;
    initData.parse = Document::FullParse;
    initData.typeCreation = Source::FromGui;
    initData.notes = dialogTool->GetNotes();
    initData.aliasSuffix = dialogTool->GetAliasSuffix();

    const bool endPoints = dialogTool->IsCreateEndPoints();

    VToolParallelCurve *curve = Create(initData);
    if (curve != nullptr)
    {
        curve->m_dialog = dialog;

        if (endPoints)
        {
            CreateEndPoints(initData.id, scene, doc, data);
        }
    }
    return curve;
}

//---------------------------------------------------------------------------------------------------------------------
auto VToolParallelCurve::Create(VToolParallelCurveInitData &initData) -> VToolParallelCurve *
{
    qreal const calcWidth = VAbstractValApplication::VApp()->toPixel(
        CheckFormula(initData.id, initData.formulaWidth, initData.data));

    const QSharedPointer<VAbstractCurve> curve = initData.data->GeometricObject<VAbstractCurve>(initData.originCurveId);

    VSplinePath splPath = curve->Offset(calcWidth, initData.name);
    if (initData.extendStart > 0 || initData.extendEnd > 0)
    {
        const Unit unit = *initData.data->GetPatternUnit();
        splPath = splPath.Extended(ToPixel(initData.extendStart, unit), ToPixel(initData.extendEnd, unit),
                                   initData.extendCurved);
        splPath.SetNameSuffix(initData.name);
        splPath.SetMainNameForHistory(initData.name);
    }
    splPath.SetColor(initData.color);
    splPath.SetPenStyle(initData.penStyle);
    splPath.SetApproximationScale(initData.approximationScale);
    splPath.SetAliasSuffix(initData.aliasSuffix);

    if (initData.typeCreation == Source::FromGui)
    {
        initData.id = initData.data->AddGObject(new VSplinePath(splPath));
    }
    else
    {
        initData.data->UpdateGObject(initData.id, new VSplinePath(splPath));
    }

    VPatternGraph *patternGraph = initData.doc->PatternGraph();
    SCASSERT(patternGraph != nullptr)

    patternGraph->AddVertex(initData.id, VNodeType::TOOL, initData.doc->PatternBlockMapper()->GetActiveId());

    const auto varData = initData.data->DataDependencyVariables();
    initData.doc->FindFormulaDependencies(initData.formulaWidth, initData.id, varData);

    initData.data->AddSpline(initData.data->GeometricObject<VAbstractBezier>(initData.id), initData.id);

    patternGraph->AddEdge(initData.originCurveId, initData.id);

    if (initData.typeCreation != Source::FromGui && initData.parse != Document::FullParse)
    {
        initData.doc->UpdateToolData(initData.id, initData.data);
    }

    if (initData.parse == Document::FullParse)
    {
        VAbstractTool::AddRecord(initData.id, Tool::ParallelCurve, initData.doc);
        auto *path = new VToolParallelCurve(initData);
        initData.scene->addItem(path);
        InitSplinePathToolConnections(initData.scene, path);
        VAbstractPattern::AddTool(initData.id, path);
        return path;
    }
    return nullptr;
}

//---------------------------------------------------------------------------------------------------------------------
auto VToolParallelCurve::GetFormulaWidth() const -> VFormula
{
    VFormula width(m_formulaWidth, getData());
    width.setToolId(m_id);
    width.setPostfix(UnitsToStr(VAbstractValApplication::VApp()->patternUnits()));
    width.Eval();
    return width;
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::SetFormulaWidth(const VFormula &value)
{
    if (!value.error())
    {
        m_formulaWidth = value.GetFormula(FormulaType::FromUser);

        QSharedPointer<VGObject> obj = VAbstractTool::data.GetGObject(m_id);
        SaveOption(obj);
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::ShowVisualization(bool show)
{
    ShowToolVisualization<VisToolParallelCurve>(show);
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::ShowContextMenu(QGraphicsSceneContextMenuEvent *event, quint32 id)
{
    Q_UNUSED(id)
    try
    {
        ContextMenu<DialogParallelCurve>(event);
    }
    catch (const VExceptionToolWasDeleted &e)
    {
        Q_UNUSED(e)
        return; // Leave this method immediately!!!
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::SaveDialog(QDomElement &domElement)
{
    SCASSERT(not m_dialog.isNull())
    QPointer<DialogParallelCurve> const dialogTool = qobject_cast<DialogParallelCurve *>(m_dialog);
    SCASSERT(not dialogTool.isNull())

    doc->SetAttribute(domElement, AttrCurve, dialogTool->GetOriginCurveId());
    doc->SetAttribute(domElement, AttrWidth, dialogTool->GetFormulaWidth());
    // Written only when used, so that other patterns stay readable for the original Valentina
    doc->SetAttributeOrRemoveIf<qreal>(domElement, attrExtendStart, dialogTool->GetExtendStart(),
                                      [](qreal value) noexcept { return value <= 0; });
    doc->SetAttributeOrRemoveIf<qreal>(domElement, attrExtendEnd, dialogTool->GetExtendEnd(),
                                      [](qreal value) noexcept { return value <= 0; });
    doc->SetAttributeOrRemoveIf<bool>(domElement, attrExtendCurved, dialogTool->IsExtendCurved(),
                                      [](bool value) noexcept { return !value; });
    doc->SetAttribute(domElement, AttrName, dialogTool->GetName());
    doc->SetAttribute(domElement, AttrColor, dialogTool->GetColor());
    doc->SetAttribute(domElement, AttrPenStyle, dialogTool->GetPenStyle());
    doc->SetAttribute(domElement, AttrAScale, dialogTool->GetApproximationScale());
    doc->SetAttributeOrRemoveIf<QString>(domElement,
                                         AttrAlias,
                                         dialogTool->GetAliasSuffix(),
                                         [](const QString &suffix) noexcept -> bool { return suffix.isEmpty(); });
    doc->SetAttributeOrRemoveIf<QString>(domElement,
                                         AttrNotes,
                                         dialogTool->GetNotes(),
                                         [](const QString &notes) noexcept -> bool { return notes.isEmpty(); });

    // We no longer need to handle suffix attribute here. The code can be removed.
    Q_STATIC_ASSERT(VPatternConverter::PatternMinVer < FormatVersion(1, 1, 1));
    if (!dialogTool->GetName().isEmpty() && domElement.hasAttribute(AttrSuffix))
    {
        domElement.removeAttribute(AttrSuffix);
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::SaveOptions(QDomElement &tag, QSharedPointer<VGObject> &obj)
{
    VToolAbstractOffsetCurve::SaveOptions(tag, obj);

    doc->SetAttribute(tag, AttrType, ToolType);
    doc->SetAttribute(tag, AttrWidth, m_formulaWidth);
    // Written only when used, so that other patterns stay readable for the original Valentina
    doc->SetAttributeOrRemoveIf<qreal>(tag, attrExtendStart, m_extendStart,
                                      [](qreal value) noexcept { return value <= 0; });
    doc->SetAttributeOrRemoveIf<qreal>(tag, attrExtendEnd, m_extendEnd,
                                      [](qreal value) noexcept { return value <= 0; });
    doc->SetAttributeOrRemoveIf<bool>(tag, attrExtendCurved, m_extendCurved,
                                      [](bool value) noexcept { return !value; });
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::SetVisualization()
{
    if (not vis.isNull())
    {
        QSharedPointer<VAbstractCurve> const curve = VAbstractTool::data.GeometricObject<VAbstractCurve>(m_id);
        auto *visual = qobject_cast<VisToolParallelCurve *>(vis);
        SCASSERT(visual != nullptr)

        const bool osSeparator = VAbstractApplication::VApp()->Settings()->GetOsSeparator();
        const VTranslateVars *trVars = VAbstractApplication::VApp()->TrVars();

        visual->SetCurveId(OriginCurveId());
        visual->SetOffsetWidth(trVars->FormulaToUser(m_formulaWidth, osSeparator));
        visual->SetExtension(m_extendStart, m_extendEnd, m_extendCurved);
        visual->SetLineStyle(LineStyleToPenStyle(curve->GetPenStyle()));
        visual->SetApproximationScale(curve->GetApproximationScale());
        visual->SetMode(Mode::Show);
        visual->RefreshGeometry();
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::ReadToolAttributes(const QDomElement &domElement)
{
    VToolAbstractOffsetCurve::ReadToolAttributes(domElement);

    m_formulaWidth = VDomDocument::GetParametrString(domElement, AttrWidth, QChar('0'));
    m_extendStart = VDomDocument::GetParametrDouble(domElement, attrExtendStart, QChar('0'));
    m_extendEnd = VDomDocument::GetParametrDouble(domElement, attrExtendEnd, QChar('0'));
    m_extendCurved = VDomDocument::GetParametrBool(domElement, attrExtendCurved, QStringLiteral("false"));
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::ApplyToolOptions(const QDomElement &oldDomElement, const QDomElement &newDomElement)
{
    ProcessOffsetCurveToolOptions(oldDomElement, newDomElement, GatherToolChanges());
}

//---------------------------------------------------------------------------------------------------------------------
VToolParallelCurve::VToolParallelCurve(const VToolParallelCurveInitData &initData, QGraphicsItem *parent)
  : VToolAbstractOffsetCurve(initData.doc,
                             initData.data,
                             initData.id,
                             initData.originCurveId,
                             initData.name,
                             initData.notes,
                             parent),
    m_formulaWidth(initData.formulaWidth),
    m_extendStart(initData.extendStart),
    m_extendEnd(initData.extendEnd),
    m_extendCurved(initData.extendCurved)
{
    SetSceneType(SceneObject::SplinePath);

    this->setFlag(QGraphicsItem::ItemIsFocusable, true); // For keyboard input focus

    ToolCreation(initData.typeCreation);
}

//---------------------------------------------------------------------------------------------------------------------
auto VToolParallelCurve::GatherToolChanges() const -> VToolAbstractOffsetCurve::ToolChanges
{
    SCASSERT(not m_dialog.isNull())
    const QPointer<DialogParallelCurve> dialogTool = qobject_cast<DialogParallelCurve *>(m_dialog);
    SCASSERT(not dialogTool.isNull())

    return {.oldName = GetName(),
            .newName = dialogTool->GetName(),
            .oldAliasSuffix = GetAliasSuffix(),
            .newAliasSuffix = dialogTool->GetAliasSuffix()};
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::CreateEndPoints(quint32 curveId,
                                         VMainGraphicsScene *scene,
                                         VAbstractPattern *doc,
                                         VContainer *data)
{
    const QStringList positions{QStringLiteral("0"), currentLength};
    for (const auto &position : positions)
    {
        VToolCutInitData initData;
        initData.formula = position;
        initData.baseCurveId = curveId;
        initData.name = doc->GenerateLabel(LabelType::NewLabel);
        initData.scene = scene;
        initData.doc = doc;
        initData.data = data;
        initData.parse = Document::FullParse;
        initData.typeCreation = Source::FromGui;
        initData.name1 = GenerateDefSubCurveName(data, curveId, QStringLiteral("__ls"), QStringLiteral("LSubCurve"),
                                                 initData.name);
        initData.name2 = GenerateDefSubCurveName(data, curveId, QStringLiteral("__rs"), QStringLiteral("RSubCurve"),
                                                 initData.name);

        VToolCutSplinePath::Create(initData);
    }
}

//---------------------------------------------------------------------------------------------------------------------
// Variables of the newest tool of this pattern block: they include everything that was drawn so far.
auto VToolParallelCurve::LatestBlockData() const -> const VContainer *
{
    const QVector<VToolRecord> *history = doc->getHistory();

    int block = -1;
    for (const auto &record : *history)
    {
        if (record.GetId() == m_id)
        {
            block = record.GetPatternBlockIndex();
            break;
        }
    }

    for (auto i = history->size() - 1; i >= 0; --i)
    {
        if (history->at(i).GetPatternBlockIndex() != block)
        {
            continue;
        }

        try
        {
            if (auto *tool = qobject_cast<VAbstractTool *>(VAbstractPattern::getTool(history->at(i).GetId())))
            {
                return tool->getData();
            }
        }
        catch (const VExceptionBadId &)
        {
            continue;
        }
    }

    return getData();
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::AddExtraActions(QMenu &menu)
{
    AddCrossActions(menu);
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::AddCurveActions(const QVector<quint32> &curveIds, QMenu &menu)
{
    for (const quint32 id : curveIds)
    {
        if (VToolParallelCurve *tool = ParallelCurveTool(id))
        {
            QMenu *curveMenu = menu.addMenu(QStringLiteral("Parallelle curve"));
            QAction *options = curveMenu->addAction(QStringLiteral("Verlengen of aanpassen"));
            options->setData(QStringList{actionOptions, QString::number(id)});
            tool->AddCrossActions(*curveMenu);
        }
    }
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::AddCrossActions(QMenu &menu)
{
    QMenu *crossMenu = menu.addMenu(QStringLiteral("Punt op kruising met"));

    const VContainer *latest = LatestBlockData();
    const QSharedPointer<VSplinePath> path = VAbstractTool::data.GeometricObject<VSplinePath>(m_id);
    const QVector<QPointF> points = path->GetPoints();
    if (points.size() < 2)
    {
        crossMenu->setEnabled(false);
        return;
    }

    const qreal tolerance = ToPixel(1, Unit::Mm);
    const auto Near = [tolerance](const QPointF &a, const QPointF &b) -> bool
    { return QLineF(a, b).length() < tolerance; };

    QSet<QPair<quint32, quint32>> seen;
    const QMap<QString, QSharedPointer<VLengthLine>> lines = latest->DataLengthLines();
    for (auto line = lines.cbegin(); line != lines.cend(); ++line)
    {
        const quint32 p1Id = line.value()->GetP1Id();
        const quint32 p2Id = line.value()->GetP2Id();
        const auto key = qMakePair(qMin(p1Id, p2Id), qMax(p1Id, p2Id));
        if (seen.contains(key))
        {
            continue;
        }
        seen.insert(key);

        try
        {
            const QSharedPointer<VPointF> p1 = latest->GeometricObject<VPointF>(p1Id);
            const QSharedPointer<VPointF> p2 = latest->GeometricObject<VPointF>(p2Id);
            const QLineF segment(static_cast<QPointF>(*p1), static_cast<QPointF>(*p2));

            for (int i = 1; i < points.size(); ++i)
            {
                QPointF crossing;
                const QLineF part(points.at(i - 1), points.at(i));
                // Lines that only touch with one of their own end points are attached already
                if (segment.intersects(part, &crossing) == QLineF::BoundedIntersection
                    && !Near(crossing, segment.p1()) && !Near(crossing, segment.p2()))
                {
                    QAction *action = crossMenu->addAction(QStringLiteral("Lijn ") + p1->name()
                                                           + QStringLiteral(" - ") + p2->name());
                    action->setData(QStringList{actionLineCrossing, QString::number(m_id), QString::number(p1Id),
                                                QString::number(p2Id)});
                    break;
                }
            }
        }
        catch (const VExceptionBadId &)
        {
            continue;
        }
    }

    // Only whole curves: the pieces made by a point on a curve cross at the same place
    const auto *objects = latest->CalculationGObjects();
    QMap<QString, quint32> curves;
    for (const auto &[id, object] : *objects)
    {
        const GOType type = object->getType();
        const bool isCurve = type == GOType::Arc || type == GOType::EllipticalArc || type == GOType::Spline
                             || type == GOType::SplinePath || type == GOType::CubicBezier
                             || type == GOType::CubicBezierPath;
        if (!isCurve || id == m_id || id == OriginCurveId() || object->getIdTool() != id)
        {
            continue;
        }

        const QSharedPointer<VAbstractCurve> curve = latest->GeometricObject<VAbstractCurve>(id);
        QPointF crossing;
        if (VToolPointOfIntersectionCurves::FindPoint(points, curve->GetPoints(), VCrossCurvesPoint::HighestPoint,
                                                      HCrossCurvesPoint::LeftmostPoint, &crossing))
        {
            curves.insert(curve->ObjectName(), id);
        }
    }

    for (auto curve = curves.cbegin(); curve != curves.cend(); ++curve)
    {
        QAction *action = crossMenu->addAction(QStringLiteral("Curve ") + curve.key());
        action->setData(QStringList{actionCurveCrossing, QString::number(m_id), QString::number(curve.value())});
    }

    crossMenu->setEnabled(!crossMenu->isEmpty());
}

//---------------------------------------------------------------------------------------------------------------------
auto VToolParallelCurve::HandleExtraAction(const QAction *action) -> bool
{
    return HandleCurveAction(action);
}

//---------------------------------------------------------------------------------------------------------------------
auto VToolParallelCurve::HandleCurveAction(const QAction *action) -> bool
{
    const QStringList values = action->data().toStringList();
    if (values.size() < 2)
    {
        return false;
    }

    const QString &kind = values.constFirst();
    if (kind != actionOptions && kind != actionLineCrossing && kind != actionCurveCrossing)
    {
        return false;
    }

    if (VToolParallelCurve *tool = ParallelCurveTool(values.at(1).toUInt()))
    {
        if (kind == actionOptions)
        {
            tool->ShowOptionsDialog<DialogParallelCurve>();
        }
        else if (kind == actionLineCrossing)
        {
            tool->CreateLineCrossing(values.at(2).toUInt(), values.at(3).toUInt());
        }
        else
        {
            tool->CreateCurveCrossing(values.at(2).toUInt());
        }
    }
    return true;
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::CreateCurveCrossing(quint32 curveId)
{
    auto *graphicsScene = qobject_cast<VMainGraphicsScene *>(scene());
    SCASSERT(graphicsScene != nullptr)

    VContainer container = *LatestBlockData();

    VToolPointOfIntersectionCurvesInitData initData;
    initData.firstCurveId = m_id;
    initData.secondCurveId = curveId;
    initData.name = doc->GenerateLabel(LabelType::NewLabel);
    initData.scene = graphicsScene;
    initData.doc = doc;
    initData.data = &container;
    initData.parse = Document::FullParse;
    initData.typeCreation = Source::FromGui;
    initData.curve1Name1 = GenerateDefSubCurveName(&container, m_id, QStringLiteral("__1ls"),
                                                   QStringLiteral("L1SubCurve"), initData.name);
    initData.curve1Name2 = GenerateDefSubCurveName(&container, m_id, QStringLiteral("__1rs"),
                                                   QStringLiteral("R1SubCurve"), initData.name);
    initData.curve2Name1 = GenerateDefSubCurveName(&container, curveId, QStringLiteral("__2ls"),
                                                   QStringLiteral("L2SubCurve"), initData.name);
    initData.curve2Name2 = GenerateDefSubCurveName(&container, curveId, QStringLiteral("__2rs"),
                                                   QStringLiteral("R2SubCurve"), initData.name);

    VToolPointOfIntersectionCurves::Create(initData);
}

//---------------------------------------------------------------------------------------------------------------------
void VToolParallelCurve::CreateLineCrossing(quint32 p1Id, quint32 p2Id)
{
    auto *graphicsScene = qobject_cast<VMainGraphicsScene *>(scene());
    SCASSERT(graphicsScene != nullptr)

    VContainer container = *LatestBlockData();
    const QSharedPointer<VPointF> p1 = container.GeometricObject<VPointF>(p1Id);
    const QSharedPointer<VPointF> p2 = container.GeometricObject<VPointF>(p2Id);

    VToolCurveIntersectAxisInitData initData;
    initData.formulaAngle = angleLine_ + p1->name() + '_' + p2->name();
    initData.basePointId = p1Id;
    initData.curveId = m_id;
    initData.typeLine = TypeLineNone;
    initData.lineColor = ColorBlack;
    initData.name = doc->GenerateLabel(LabelType::NewLabel);
    initData.scene = graphicsScene;
    initData.doc = doc;
    initData.data = &container;
    initData.parse = Document::FullParse;
    initData.typeCreation = Source::FromGui;
    initData.name1 = GenerateDefSubCurveName(&container, m_id, QStringLiteral("__ls"), QStringLiteral("LSubCurve"),
                                             initData.name);
    initData.name2 = GenerateDefSubCurveName(&container, m_id, QStringLiteral("__rs"), QStringLiteral("RSubCurve"),
                                             initData.name);

    VToolCurveIntersectAxis::Create(initData);
}

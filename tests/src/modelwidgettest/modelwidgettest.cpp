/*
# PostgreSQL Database Modeler (pgModeler)
#
# (c) Copyright 2006-2026 - Raphael Araújo e Silva <raphael@pgmodeler.io>
#
# DEVELOPMENT, MAINTENANCE AND COMMERCIAL DISTRIBUTION BY:
# Nullptr Labs Software e Tecnologia LTDA <contact@nullptrlabs.io>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation version 3.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# The complete text of GPLv3 is at LICENSE file on source code root directory.
# Also, you can get the complete GNU General Public License at <http://www.gnu.org/licenses/>
*/

#include <QtTest/QtTest>
#include <QTableWidget>
#include <QPlainTextEdit>
#include <QFormLayout>
#include <QPushButton>
#include <QSettings>
#include <QTreeWidget>
#include <QToolTip>
#include "mdmconstraints.h"
#include <QCryptographicHash>
#include <QScrollBar>
#include "mdmchangeregister.h"
#include "mdmprojection.h"
#include "mdmverification.h"
#include "mdmsystemoperators.h"
#include <QTabWidget>
#include <QTimer>
#include <QPointer>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneHelpEvent>
#include <QComboBox>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QToolBar>
#include <QToolButton>
#include "mainwindow.h"
#include "aboutwidget.h"
#include "updatenotifierwidget.h"
#include "mdmcolumnform.h"
#include "mdmstandardcolumns.h"
#include "mdmexternalform.h"
#include "mdmrelationshipform.h"
#include "modelwidget.h"
#include "modelnavigationwidget.h"
#include "modeloverviewwidget.h"
#include "generalconfigwidget.h"
#include "objectrenamewidget.h"
#include "tablerelswidget.h"
#include "sceneinfowidget.h"
#include "utilsns.h"
#include "baseform.h"
#include "baseobjectwidget.h"
#include "columnwidget.h"
#include "databasemodel.h"
#include "schema.h"
#include "table.h"
#include "column.h"
#include "constraint.h"
#include "trigger.h"
#include "index.h"
#include "function.h"
#include "operator.h"
#include "defaultlanguages.h"
#include "relationship.h"
#include "relationshipview.h"
#include "textbox.h"
#include "tableview.h"
#include "relmarkeritem.h"
#include "objectsscene.h"
#include "operationlist.h"
#include "operationlistwidget.h"
#include "permission.h"
#include "sequence.h"
#include "basegraphicobject.h"
#include "taskprogresswidget.h"
#include "pgmodelerunittest.h"

/*! \brief In schema-segmentation mode, a Schema and its children must always land in the same
ObjectsScene, since SchemaView::configureObject()
computes its bounding rect directly from its children's positions without ever mapping between
scenes. Table is used as the representative child type here -- Table/View/ForeignTable all
resolve their target scene through the same ModelWidget::getSchemaScene() call. */
class ModelWidgetTest: public QObject, public PgModelerUnitTest {
	Q_OBJECT

	public:
		ModelWidgetTest() : PgModelerUnitTest(SCHEMASDIR){}

	private slots:
		void schemaAndItsTablesShareTheSameScene();
		void continuousEffectivityRoundTrip_data();
		void continuousEffectivityRoundTrip();
		void mdmVerificationRepairsAnOpenedModel();
		void mdmVerificationReportsModuleIdentityConflicts();
		void migrationProjectionShowsSavedSettingsAndReport_data();
		void migrationProjectionShowsSavedSettingsAndReport();
		void changeRegisterPanelEditsAndRestoresTables();
		void changeRegisterRestoresMainAndLanguageTablesTogether();
		void rebasesColumnOrderWithoutLosingDraftEdits();
		void registerTracksExistingAndNewTablesDifferently_data();
		void registerTracksExistingAndNewTablesDifferently();
		void registerRejectsOccupiedRestoreNamesAfterReload();
		void registerRepairsLegacyIdentityAndIgnoresAudit();
		void registerRestoresDescriptiveLinkAndUndoRedo_data();
		void registerRestoresDescriptiveLinkAndUndoRedo();
		void rebaseDoesNotMergeReplacementColumnIntoRenamedOriginal();
		void draftTableStatusSurvivesSaveAndRebase();
		void draftTableFooterAndRegisterStayInSync();
		void draftColumnStatusSurvivesSaveAndRebase();
		void tracksDomainsAndRendersPostgresTypeAliases();
		void synchronizesTranslatedCheckNamesAndReportsUnexpectedConstraints();
		void convertsMdmRelationshipTypeWithoutMovingModule();
		void differentSchemasGetDifferentScenes();
		void discardingAndRecreatingRelationshipViewSurvivesModelClose();
		void relocatingTablesTogetherPreservesTheirRelationship();
		void relocatingTableIntoPartnersSceneClearsBothRelMarkerMarkers();
		void undoRedoOfTablesMovedTogetherKeepsExactlyOneRelationshipView();
		void undoRedoOfTableWithTwoRelMarkerRelationshipsLeavesNoOrphanedView();
		void thresholdModeOpensNewSceneAfterCrossingCount();
		void thresholdModeSceneAssignmentSurvivesSaveAndReload();
		void changingThresholdRebucketsScenesOnReload();
		void thresholdModeCrossSceneRelationshipGetsRelMarkerMarkers();
		void thresholdModeDoesNotRebalanceEmptiedScenes();
		void segmentedModesNeverCreateSchemaRectangles();
		void pendingSegmentationChangesDoNotApplyUntilReload();
		void schemaSegmentationScenesComboStaysInSyncWithSchemaNames();
		void pgCatalogChildrenShareItsSceneAfterSchemaSegmentedReload();
		void nonActiveSceneRectsMatchTheirItemsAfterReload();
		void savingWritesLegacySceneRectAsUnionOfAllScenes();
		void lastSceneSurvivesSaveAndReload();
		void perSceneRectsSurviveSaveAndReload();
		void reloadingModelActivatesTheSavedLastScene();
		void invalidLastSceneFallsBackToFirstScene();
		void fase3EndToEndSchemaSegmentedReloadPreservesFocusAndSegmentation();
		void legacyFileWithOnlyLegacySceneRectLoadsWithoutError();
		void pgCatalogNeverNamesTheSceneOutsideOfSchemaSegmentation();
		void cascadeRemovalOfFocusedSchemaWithCrossSceneChildrenDestroysSceneAndUndoRestoresIt();
		void cascadeDeleteThroughRealActionReachesTransitivelyReferencedObjects();
		void moveToSceneMovesTextboxFreelyEvenInSchemaSegmentationMode();
		void moveToSceneSkipsTableInSchemaSegmentationModeAndAlerts();
		void moveToSceneMovesTableFreelyInThresholdMode();
		void moveToSceneChangeSurvivesUndo();
		void movedTextboxScenePersistsAcrossSaveAndReload();
		void moveToSceneAdjustsDestinationSceneRectForTextbox();
		void moveToSceneAdjustsDestinationSceneRectForTable();
		void moveToSceneUndoRestoresTextboxToItsOriginScene();
		void selectSchemaChildrenSpansMultipleScenesInThresholdMode();
		void switchingActiveSceneNoLongerClearsSelection();
		void handleObjectsMovementOnlyRegistersObjectsFromTheEmittingScene();
		void selectionResetInOneSceneClearsEveryOtherScene();
		void clickOnEmptySceneWithNothingLocallySelectedStillClearsOtherScenes();
		void selectAllObjectsOfTypeSpansMultipleScenes();
		void cancelingRelationshipCreationClearsLogicalSelectionToo();
		void displaysMdmModelerIdentityWithoutUpdateChecks();
		void createsRootAndNestedModulesFromToolbar();
		void createsMdmColumnsWithTypeParameters();
		void keepsMdmCliColumnsInMemoryUntilExplicitSave();
		void createsAndPersistsDefaultRoot();
		void togglesAndPersistsPhysicalRootVisibility();
		void showsAndEditsMdmConstraints();
		void createsMdmConstraintsFromSelection();
		void platformDraftConstraintControls();
		void opensTableEditorAndContextMenuWithoutSelecting();
		void retainsMdmTableSizeWhenContentIsRemoved();
		void connectsAndRewiresExistingMdmModules();
		void drawsMembershipEndpointDuringTableDrag();
		void mdmRoutingMovesAcrossTableSidesWithFewestBends();
		void mdmRoutingUsesFreeLanesAndAvoidsTables();
		void foldsMdmCatalogsAndTogglesLanguageExtensions();
		void creatingModuleByDraggingMdmRelationship_data();
		void creatingModuleByDraggingMdmRelationship();
		void switchingSceneMidRelationshipLineToolCancelsIt();
		void selectingARelMarkerClearsObjectSelectionAndOtherRelMarkers();
		void selectingARegularObjectClearsAnySelectedRelMarker();
		void relMarkerCustomPositionSurvivesSaveAndReload();
		void loadModelCanBeCancelledMidLoad();
		void taskProgressWidgetCancelButtonSurvivesShow();
		void rearrangeAlgorithmsRespectSceneScopeInThresholdMode();
		void doubleClickingARelMarkerEmitsItsTable();
		void closingModelWidgetDestroysItsDatabaseModel();
		void tableRelsWidgetListsAndRefreshesRelationships();
		void crossSceneRelsWidgetIgnoresStaleRelationship();
		void crossSceneRelsWidgetSurvivesItsTableBeingRemoved();
		void hiddenRelationshipsAreRoutedToTheRelMarker();
		void selfRelationshipIsHiddenOnlyOnce();
		void hiddenAndCrossSceneRelationshipsAreCountedSeparately();
		void relocatingATableReclassifiesItsHiddenRelationships();
		void hideRelationshipsOptionSurvivesSaveAndReload();
		void forcingHideRelationshipsOnLoadOverridesTheFile();
		void toggleRelsButtonIsCheckedWhileRelationshipsAreVisible();
		void tableRelsWidgetSeparatesHiddenAndCrossRelationships();
		void tableRelsWidgetKeepsTheRelationshipOfEachRowWhenSorted();
		void duplicatingATableKeepsItsPastedChildrenOwnedByTheNewTable();
		void duplicatingATableRegistersItsPastedChildrenOnTheOperationList();
		void pastingTableChildrenOntoAnotherTableKeepsThem();
		void duplicatingATableWithDefaultNameDisambiguationCopiesAllItsChildren();
		void duplicatingTheSameTableTwiceWithDefaultNameDisambiguation();
		void duplicatingNonTableObjectsStillGetsAUniqueName();
		void switchingSceneUpdatesTheOpenedOverview();
		void formsOfPreAllocatedObjectsCancelOnlyWhenClosed_data();
		void formsOfPreAllocatedObjectsCancelOnlyWhenClosed();
		void cancelingTheFormOfAnExistingTableRevertsItsChanges_data();
		void cancelingTheFormOfAnExistingTableRevertsItsChanges();
		void importsAndEditsExternalWithDependentKeys();
		void createsManualExternalAndPreservesItsPath();
		void targetsClickedRelationshipWithoutReplacingSelection();
};

void ModelWidgetTest::schemaAndItsTablesShareTheSameScene()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		//This test exercises schema-segmentation specifically -- opt in explicitly, it's no longer the default
		db_model->setSegmentationMode(DatabaseModel::SegBySchema);

		db_model->createSystemObjects(true);

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		db_model->addSchema(schema_a);

		Table *table = new Table;
		table->setName("table_a");
		table->setSchema(schema_a);
		db_model->addTable(table);

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(schema_a);
		db_model->addTable(table_b);

		ObjectsScene *schema_scene = model_wgt.getSchemaScene(schema_a);

		QVERIFY(schema_scene != nullptr);
		QCOMPARE(model_wgt.getSceneForObject(table), schema_scene);
		QCOMPARE(model_wgt.getSceneForObject(table_b), schema_scene);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void ModelWidgetTest::differentSchemasGetDifferentScenes()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		//This test exercises schema-segmentation specifically -- opt in explicitly, it's no longer the default
		db_model->setSegmentationMode(DatabaseModel::SegBySchema);

		db_model->createSystemObjects(true);

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		db_model->addSchema(schema_a);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));

		QVERIFY(public_sch != nullptr);
		QVERIFY(model_wgt.getSchemaScene(schema_a) != model_wgt.getSchemaScene(public_sch));
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Regression test for a SIGSEGV found while testing schema removal: relocating an existing
RelationshipView across scenes via the now-removed ObjectsScene::relocateItem() left some of the
view's internal line items (lines/fk_lines/pk_lines/src_cf_lines/dst_cf_lines) with corrupted memory
that only crashed later, when the view was finally destroyed (confirmed with gdb: the bad item's
vtable pointer no longer pointed into Qt's library, not merely a stale scene reference). Multiple
attempts to fix relocateItem() itself (forcing children to re-register with the new scene, via
setParentItem() round-trips and full removeFromGroup()/addToGroup() cycles) failed identically. The
fix discards the old view and constructs a fresh one directly in the destination scene instead --
and, per a later decision to avoid this whole class of Qt-internal hazard everywhere, every item
type relocated between scenes (tables via ModelWidget::relocateObjectView(), relationships via
ModelWidget::routeRelationship()) now follows the same discard+recreate pattern, and
ObjectsScene::relocateItem() itself was deleted. This test reproduces the discard+recreate sequence
directly at the lowest level (scene->removeItem() + scene->addItem(new ...)) and confirms the model
closes cleanly -- see relocatingTablesTogetherPreservesTheirRelationship() below for the same fix
exercised through the real ModelWidget::relocateObjectView() path. */
void ModelWidgetTest::discardingAndRecreatingRelationshipViewSurvivesModelClose()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		//This test exercises schema-segmentation specifically -- opt in explicitly, it's no longer the default
		db_model->setSegmentationMode(DatabaseModel::SegBySchema);

		db_model->createSystemObjects(true);

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		db_model->addSchema(schema_a);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_a);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(schema_a);

		db_model->addTable(table_a);
		db_model->addTable(table_b);

		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
		db_model->addRelationship(rel);

		ObjectsScene *scene_a = model_wgt.getSceneForObject(table_a);
		ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);
		QGraphicsItem *rel_item = dynamic_cast<QGraphicsItem *>(rel->getOverlyingObject());

		QVERIFY(scene_a != nullptr);
		QVERIFY(scene_b != nullptr);
		QVERIFY(scene_a != scene_b);
		QVERIFY(rel_item != nullptr);
		QCOMPARE(rel_item->scene(), scene_a);

		/* Real usage always relocates the table(s) first (moveToSchema()/relocateEditedObject(), via
		 * ModelWidget::relocateObjectView()) and only then calls relocateRelationshipView() once the
		 * partner already shares the destination scene -- reproduce that same discard+recreate
		 * sequence here for both tables and the relationship */
		QGraphicsItem *table_a_item = dynamic_cast<QGraphicsItem *>(table_a->getOverlyingObject());
		QGraphicsItem *table_b_item = dynamic_cast<QGraphicsItem *>(table_b->getOverlyingObject());

		scene_a->removeItem(table_a_item);
		scene_b->addItem(new TableView(table_a));

		scene_a->removeItem(table_b_item);
		scene_b->addItem(new TableView(table_b));

		//Same sequence as ModelWidget::relocateRelationshipView(): discard the old view, build a fresh one
		scene_a->removeItem(rel_item);
		scene_b->addItem(new RelationshipView(rel));

		QGraphicsItem *new_rel_item = dynamic_cast<QGraphicsItem *>(rel->getOverlyingObject());

		QVERIFY(new_rel_item != nullptr);
		QVERIFY(new_rel_item != rel_item);
		QCOMPARE(new_rel_item->scene(), scene_b);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	//model_wgt goes out of scope here -- this used to SIGSEGV inside the stale RelationshipView's destructor
}

/*! \brief Regression test for a bug found right after the fix above: ModelWidget::
relocateObjectView() discarded and rebuilt a table's TableView, but connected_rels/external_rels
(which relationships the table is tracking) live on the *view instance*, not the model -- so a
brand new TableView always starts with both lists empty. relocateObjectView() is public (also used
directly by moveToSchema()/relocateEditedObject()), so it's exercised here the same way. Two tables
that already share a same-scene relationship (a real RelationshipView) are relocated together, one
after another, into a new schema's scene -- the relationship must survive as a real RelationshipView
in the new scene, not be silently dropped. */
void ModelWidgetTest::relocatingTablesTogetherPreservesTheirRelationship()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		//This test exercises schema-segmentation specifically -- opt in explicitly, it's no longer the default
		db_model->setSegmentationMode(DatabaseModel::SegBySchema);

		db_model->createSystemObjects(true);

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		db_model->addSchema(schema_a);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_a);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(schema_a);

		db_model->addTable(table_a);
		db_model->addTable(table_b);

		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
		db_model->addRelationship(rel);

		ObjectsScene *scene_a = model_wgt.getSceneForObject(table_a);
		ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);

		QVERIFY(scene_a != nullptr);
		QVERIFY(scene_b != nullptr);
		QVERIFY(scene_a != scene_b);
		QVERIFY(model_wgt.getSceneForObject(rel) == scene_a);

		//Same call moveToSchema()/relocateEditedObject() make for each relocated object, in the same order
		model_wgt.relocateObjectView(table_a, scene_b);
		model_wgt.relocateObjectView(table_b, scene_b);

		QCOMPARE(model_wgt.getSceneForObject(table_a), scene_b);
		QCOMPARE(model_wgt.getSceneForObject(table_b), scene_b);

		QGraphicsItem *rel_item = dynamic_cast<QGraphicsItem *>(rel->getOverlyingObject());

		QVERIFY2(rel_item != nullptr, "relationship lost its view instead of being re-routed after both tables moved together");
		QCOMPARE(rel_item->scene(), scene_b);

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject()),
									 *table_b_view = dynamic_cast<BaseTableView *>(table_b->getOverlyingObject());

		QCOMPARE(table_a_view->getConnectRelsCount(), 1);
		QCOMPARE(table_b_view->getConnectRelsCount(), 1);
		QCOMPARE(table_a_view->getExternalRelsCount(), 0);
		QCOMPARE(table_b_view->getExternalRelsCount(), 0);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Regression test for a bug the user found manually: relocateObjectView() removed a
relationship from the partner table's external list when it stopped being cross-scene, but never
did the same on the *relocated* table's own old view -- its relationship marker (a standalone
QGraphicsItem added directly to the scene, not a Qt child of the table's item) was never a Qt child
of anything removeObjectView() touched, so it stayed behind, still rendered in the table's old
scene, for as long as that scene lived. Table A (schema A) and table B (schema B) start with a
cross-scene relationship (external on both, a relationship marker on each). Relocating table A into
table B's scene turns the relationship into a real RelationshipView -- both relationship markers must be
gone, and table A's old scene must have nothing left in it. */
void ModelWidgetTest::relocatingTableIntoPartnersSceneClearsBothRelMarkerMarkers()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		//This test exercises schema-segmentation specifically -- opt in explicitly, it's no longer the default
		db_model->setSegmentationMode(DatabaseModel::SegBySchema);

		db_model->createSystemObjects(true);

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		db_model->addSchema(schema_a);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_a);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(schema_b);

		db_model->addTable(table_a);
		db_model->addTable(table_b);

		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
		db_model->addRelationship(rel);

		ObjectsScene *scene_a = model_wgt.getSceneForObject(table_a);
		ObjectsScene *scene_b = model_wgt.getSceneForObject(table_b);

		QVERIFY(scene_a != nullptr);
		QVERIFY(scene_b != nullptr);
		QVERIFY(scene_a != scene_b);

		//Cross-scene at insertion time -- no RelationshipView, a relationship marker on each table instead
		QVERIFY(rel->getOverlyingObject() == nullptr);

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject()),
									 *table_b_view = dynamic_cast<BaseTableView *>(table_b->getOverlyingObject());

		QVERIFY(table_a_view->getRelMarkerItem() != nullptr);
		QVERIFY(table_b_view->getRelMarkerItem() != nullptr);
		QCOMPARE(table_a_view->getRelMarkerItem()->scene(), static_cast<QGraphicsScene *>(scene_a));
		QCOMPARE(table_b_view->getRelMarkerItem()->scene(), static_cast<QGraphicsScene *>(scene_b));

		model_wgt.relocateObjectView(table_a, scene_b);

		QGraphicsItem *rel_item = dynamic_cast<QGraphicsItem *>(rel->getOverlyingObject());

		QVERIFY2(rel_item != nullptr, "relationship should have become a real RelationshipView once both tables shared a scene");
		QCOMPARE(rel_item->scene(), scene_b);

		table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());

		QVERIFY2(table_a_view->getRelMarkerItem() == nullptr, "table_a's new view still has a relationship marker");
		QVERIFY2(table_b_view->getRelMarkerItem() == nullptr, "table_b's relationship marker was left behind");

		//scene_a still legitimately has schema_a's own SchemaView (this test never reassigns table_a's
		//model-level schema) plus the usual scene infrastructure (rel_line, selection_rect...) -- what
		//must NOT be there anymore is the orphaned RelMarkerItem
		bool rel_marker_left_in_old_scene = false;

		for(auto &item : scene_a->items())
			rel_marker_left_in_old_scene |= (dynamic_cast<RelMarkerItem *>(item) != nullptr);

		QVERIFY2(!rel_marker_left_in_old_scene, "table_a's old scene still has the orphaned relationship marker in it");
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Regression test for a leak the user caught manually with ASan: redoing a moveToSchema()
that relocated two related tables together left an orphaned RelationshipView allocation behind
(LeakSanitizer traced it to ModelWidget::routeRelationship(), called from both the rels and the
ext_rels loop in relocateObjectView() -- see the ASan report attached to this session). Reproduces
moveToSchema()'s exact production sequence for each table in turn -- op_list->registerObject(),
setSchema(), relocateObjectView(), chained via startOperationChain()/finishOperationChain() the same
way moveToSchema() does -- then drives OperationList::undoOperation()/redoOperation() directly,
which is what now reaches ModelWidget::handleObjectSchemaChanged() through
OperationList::s_operationExecuted(). Asserts the relationship ends up with exactly one
RelationshipView in the destination scene after undo+redo, not a duplicate/orphaned one. */
void ModelWidgetTest::undoRedoOfTablesMovedTogetherKeepsExactlyOneRelationshipView()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		//This test exercises schema-segmentation specifically -- opt in explicitly, it's no longer the default
		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		OperationList *op_list = model_wgt.getOperationList();

		db_model->createSystemObjects(true);

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		db_model->addSchema(schema_a);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_a);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(schema_a);

		db_model->addTable(table_a);
		db_model->addTable(table_b);

		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
		db_model->addRelationship(rel);

		ObjectsScene *scene_a = model_wgt.getSceneForObject(table_a);
		ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);

		QVERIFY(scene_a != nullptr);
		QVERIFY(scene_b != nullptr);
		QVERIFY(scene_a != scene_b);

		//Same sequence moveToSchema() runs for each selected object, in the same order, chained the same way
		op_list->startOperationChain();

		for(BaseObject *obj : std::vector<BaseObject *>{ table_a, table_b })
		{
			op_list->registerObject(obj, Operation::ObjModified, -1);
			obj->clearDependencies();
			obj->setSchema(schema_b);
			obj->updateDependencies();
			model_wgt.relocateObjectView(dynamic_cast<BaseGraphicObject *>(obj), scene_b);
		}

		op_list->finishOperationChain();

		QGraphicsItem *rel_item = dynamic_cast<QGraphicsItem *>(rel->getOverlyingObject());

		QVERIFY2(rel_item != nullptr, "relationship should be a real RelationshipView once both tables share scene_b");
		QCOMPARE(rel_item->scene(), scene_b);

		//Undo the whole chain, then redo it -- this is exactly what the user's manual test did when ASan caught the leak
		op_list->undoOperation();

		QCOMPARE(model_wgt.getSceneForObject(table_a), scene_a);
		QCOMPARE(model_wgt.getSceneForObject(table_b), scene_a);

		op_list->redoOperation();

		QCOMPARE(model_wgt.getSceneForObject(table_a), scene_b);
		QCOMPARE(model_wgt.getSceneForObject(table_b), scene_b);

		rel_item = dynamic_cast<QGraphicsItem *>(rel->getOverlyingObject());

		QVERIFY2(rel_item != nullptr, "relationship lost its view after undo+redo");
		QCOMPARE(rel_item->scene(), scene_b);

		//Exactly one RelationshipView for this relationship must be alive in scene_b -- an orphaned
		//extra one, still allocated but unreachable from rel->getOverlyingObject(), is the leak itself
		int rel_view_count = 0;

		for(auto &item : scene_b->items())
		{
			RelationshipView *rv = dynamic_cast<RelationshipView *>(item);

			if(rv && rv->getUnderlyingObject() == rel)
				rel_view_count++;
		}

		QCOMPARE(rel_view_count, 1);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Regression test reproducing the user's exact manual repro for the leak in the attached ASan
report: pick a table in schema "public" that has a relationship marker representing two cross-scene
relationships (both partners already living together in one other schema), move it there (both
relationships become real RelationshipViews), undo (table back in public, both relationships demoted
back to cut-off), then redo -- this last step is not something the user explicitly narrated doing,
but the ASan stack is unambiguous (OperationListWidget::redoOperation() is on it), so it's included
here to match the proven repro rather than the literal narration. Unlike
undoRedoOfTablesMovedTogetherKeepsExactlyOneRelationshipView() above, only the ONE table is
registered/moved (matching moveToSchema() selecting a single table, not two chained together), and
both of its relationships are cut-off (external) rather than one real one external. */
void ModelWidgetTest::undoRedoOfTableWithTwoRelMarkerRelationshipsLeavesNoOrphanedView()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		//This test exercises schema-segmentation specifically -- opt in explicitly, it's no longer the default
		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		OperationList *op_list = model_wgt.getOperationList();

		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_dest = new Schema;
		schema_dest->setName("schema_dest");
		db_model->addSchema(schema_dest);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_pub);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);

		//table_b/table_c are table_a's two partners -- both already share schema_dest, unlike table_a
		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(schema_dest);

		Table *table_c = new Table;
		table_c->setName("table_c");
		table_c->setSchema(schema_dest);

		db_model->addTable(table_a);
		db_model->addTable(table_b);
		db_model->addTable(table_c);

		Relationship *rel_ab = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
		db_model->addRelationship(rel_ab);

		Relationship *rel_ac = new Relationship(BaseRelationship::Relationship1n, table_a, table_c);
		db_model->addRelationship(rel_ac);

		ObjectsScene *scene_pub = model_wgt.getSceneForObject(table_a);
		ObjectsScene *scene_dest = model_wgt.getSchemaScene(schema_dest);

		QVERIFY(scene_pub != nullptr);
		QVERIFY(scene_dest != nullptr);
		QVERIFY(scene_pub != scene_dest);

		//Both cross-scene at insertion -- table_a's relationship marker represents the two of them
		QVERIFY(rel_ab->getOverlyingObject() == nullptr);
		QVERIFY(rel_ac->getOverlyingObject() == nullptr);

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());
		QCOMPARE(table_a_view->getExternalRelsCount(), 2);
		QVERIFY(table_a_view->getRelMarkerItem() != nullptr);

		//Same call moveToSchema() makes for the single selected object
		op_list->registerObject(table_a, Operation::ObjModified, -1);
		table_a->clearDependencies();
		table_a->setSchema(schema_dest);
		table_a->updateDependencies();
		model_wgt.relocateObjectView(table_a, scene_dest);

		QCOMPARE(model_wgt.getSceneForObject(table_a), scene_dest);
		QVERIFY2(dynamic_cast<QGraphicsItem *>(rel_ab->getOverlyingObject()) != nullptr, "rel_ab should have become a real RelationshipView");
		QVERIFY2(dynamic_cast<QGraphicsItem *>(rel_ac->getOverlyingObject()) != nullptr, "rel_ac should have become a real RelationshipView");

		//Undo -- table_a back in public, both relationships demoted back to cut-off
		op_list->undoOperation();

		QCOMPARE(model_wgt.getSceneForObject(table_a), scene_pub);
		QVERIFY(rel_ab->getOverlyingObject() == nullptr);
		QVERIFY(rel_ac->getOverlyingObject() == nullptr);

		//User confirmed navigating to scene_dest's tab in between undo and redo -- switch the active scene the same way
		model_wgt.setActiveScene(model_wgt.getScenes().indexOf(scene_dest));

		//Redo -- table_a moves to schema_dest again, exactly as ASan's stack (OperationList::redoOperation()) proves happened
		op_list->redoOperation();

		QCOMPARE(model_wgt.getSceneForObject(table_a), scene_dest);

		QGraphicsItem *rel_ab_item = dynamic_cast<QGraphicsItem *>(rel_ab->getOverlyingObject()),
									*rel_ac_item = dynamic_cast<QGraphicsItem *>(rel_ac->getOverlyingObject());

		QVERIFY2(rel_ab_item != nullptr, "rel_ab lost its view after undo+redo");
		QVERIFY2(rel_ac_item != nullptr, "rel_ac lost its view after undo+redo");
		QCOMPARE(rel_ab_item->scene(), scene_dest);
		QCOMPARE(rel_ac_item->scene(), scene_dest);

		//Exactly one RelationshipView per relationship must be alive in scene_dest -- an orphaned
		//extra one, still allocated but unreachable from getOverlyingObject(), is the leak itself
		int rel_ab_count = 0, rel_ac_count = 0;

		for(auto &item : scene_dest->items())
		{
			RelationshipView *rv = dynamic_cast<RelationshipView *>(item);

			if(!rv)
				continue;

			if(rv->getUnderlyingObject() == rel_ab)
				rel_ab_count++;
			else if(rv->getUnderlyingObject() == rel_ac)
				rel_ac_count++;
		}

		QCOMPARE(rel_ab_count, 1);
		QCOMPARE(rel_ac_count, 1);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief In threshold-segmentation mode, the Table/View/ForeignTable insertion counter opens a
new scene only once getSegThreshold() insertions
have landed in the current one -- the insertion that crosses the threshold still belongs to the
old scene, and only the next one after it goes to the freshly-opened scene. */
void ModelWidgetTest::thresholdModeOpensNewSceneAfterCrossingCount()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(public_sch != nullptr);

		//No SchemaView exists in threshold mode -- grab the sole scene created so far directly
		ObjectsScene *first_scene = model_wgt.getScene(0);
		Table *last_table = nullptr;

		for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
		{
			Table *table = new Table;
			table->setName(QString("table_%1").arg(i));
			table->setSchema(public_sch);
			db_model->addTable(table);
			last_table = table;
		}

		QCOMPARE(model_wgt.getSceneForObject(last_table), first_scene);
		QCOMPARE(model_wgt.getScenes().size(), 2);

		Table *overflow_table = new Table;
		overflow_table->setName("table_overflow");
		overflow_table->setSchema(public_sch);
		db_model->addTable(overflow_table);

		QVERIFY(model_wgt.getSceneForObject(overflow_table) != first_scene);
		QCOMPARE(model_wgt.getScenes().size(), 2);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Each Table's persisted `scene` attribute must survive a save/reload round-trip and route
it back to the same scene bucket, and
threshold_obj_count must be reseeded from the reloaded data instead of restarting at zero -- otherwise
a single insertion right after reload would open a spurious extra scene instead of resuming the one
already left partially filled by the file. */
void ModelWidgetTest::thresholdModeSceneAssignmentSurvivesSaveAndReload()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_threshold_reload.dbm");

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegByThreshold);

			//The saved (pending) mode is what gets persisted -- set it too so the reload below picks it up
			db_model->setSavedSegmentationMode(DatabaseModel::SegByThreshold);

			db_model->createSystemObjects(true);

			Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
			QVERIFY(public_sch != nullptr);

			for(unsigned i = 0; i < db_model->getSegThreshold() + 5; i++)
			{
				Table *table = new Table;
				table->setName(QString("table_%1").arg(i));
				table->setSchema(public_sch);
				db_model->addTable(table);
			}

			QCOMPARE(model_wgt.getScenes().size(), 2);
			db_model->saveModel(tmp_file, SchemaParser::XmlCode);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			//The active mode comes from the file's persisted seg-mode attribute now (set above), not from here
			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			QCOMPARE(model_wgt.getScenes().size(), 2);

			ObjectsScene *last_scene = model_wgt.getScenes().last();

			//The very first table crosses the threshold count much later -- it stays in the first scene
			Table *table_0 = dynamic_cast<Table *>(db_model->getObject("table_0", ObjectType::Table));
			QVERIFY(table_0 != nullptr);
			QCOMPARE(model_wgt.getSceneForObject(table_0), model_wgt.getScenes().first());

			//The last table (getSegThreshold() + 4) was the overflow that landed in the second scene
			Table *overflow_table = dynamic_cast<Table *>(db_model->getObject(
					QString("table_%1").arg(db_model->getSegThreshold() + 4), ObjectType::Table));
			QVERIFY(overflow_table != nullptr);
			QCOMPARE(model_wgt.getSceneForObject(overflow_table), last_scene);

			Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
			Table *new_table = new Table;
			new_table->setName("table_after_reload");
			new_table->setSchema(public_sch);
			db_model->addTable(new_table);

			//The threshold counter must resume from the reloaded occupancy, not restart at zero
			QCOMPARE(model_wgt.getScenes().size(), 2);
			QCOMPARE(model_wgt.getSceneForObject(new_table), last_scene);
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Changing seg-threshold and saving without touching any Table/View/ForeignTable leaves
the per-object scene indices AND the per-scene rects on disk still reflecting the OLD threshold --
a plain reload must detect that mismatch, redo the bucketing under the new threshold, and recompute
every scene's rect from its real (now different) contents instead of trusting either stale value.
This guards two bug reports: changing the threshold from the UI silently had no effect on an
already-segmented model no matter how many times it was reloaded, and once that was fixed, tables
merged into a scene whose rect was still the old, narrower one ended up positioned outside it --
unreachable by scrolling, effectively "disappeared". */
void ModelWidgetTest::changingThresholdRebucketsScenesOnReload()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_threshold_rebucket.dbm");

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
			db_model->setSavedSegmentationMode(DatabaseModel::SegByThreshold);
			db_model->setSegThreshold(5);
			db_model->setSavedSegThreshold(5);

			db_model->createSystemObjects(true);

			Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
			QVERIFY(public_sch != nullptr);

			/* Each old-scene batch of 5 gets positions far apart from the others -- mirrors how
			 * unrelated scenes end up with unrelated coordinate ranges in a real model, so a stale
			 * rect fitted to only one batch can be shown to provably not contain another's */
			for(unsigned i = 0; i < 12; i++)
			{
				Table *table = new Table;
				table->setName(QString("table_%1").arg(i));
				table->setSchema(public_sch);
				table->setPosition(QPointF((i / 5) * 9000, (i / 5) * 9000));
				db_model->addTable(table);
			}

			//12 tables at threshold 5 -> 3 occupied scenes (5, 5, 2)
			QCOMPARE(model_wgt.getScenes().size(), 3);

			model_wgt.saveModel(tmp_file);

			/* Widen the threshold well past the object count without touching any table -- the scene
			 * indices and per-scene rects already on disk still reflect the threshold of 5 that
			 * produced them */
			model_wgt.setPendingSceneThreshold(1000);
			model_wgt.saveModel(tmp_file);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			QCOMPARE(db_model->getSegThreshold(), 1000u);

			//12 tables under threshold 1000 all belong in a single scene -- the stale indices must have been discarded
			QCOMPARE(model_wgt.getScenes().size(), 1);

			ObjectsScene *merged_scene = model_wgt.getScenes().first();

			//Every table's real position must fall within the scene's rect, not just the batch a stale persisted rect happened to fit
			for(unsigned i = 0; i < 12; i++)
			{
				Table *table = dynamic_cast<Table *>(db_model->getObject(QString("table_%1").arg(i), ObjectType::Table));
				QVERIFY(table != nullptr);

				QGraphicsItem *item = dynamic_cast<QGraphicsItem *>(table->getOverlyingObject());
				QVERIFY(item != nullptr);

				QVERIFY2(merged_scene->sceneRect().contains(item->sceneBoundingRect()),
								 qPrintable(QString("table_%1 fell outside the merged scene's rect").arg(i)));
			}
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief A relationship between two tables that end up in different scenes purely because of
threshold routing must behave exactly like a cross-scene relationship in schema-segmentation mode:
no RelationshipView gets created, and each table draws its own relationship marker instead. */
void ModelWidgetTest::thresholdModeCrossSceneRelationshipGetsRelMarkerMarkers()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(public_sch != nullptr);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(public_sch);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);

		db_model->addTable(table_a);

		//Fill up the first scene so the next table lands in a freshly-opened second one
		for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
		{
			Table *filler = new Table;
			filler->setName(QString("filler_%1").arg(i));
			filler->setSchema(public_sch);
			db_model->addTable(filler);
		}

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(public_sch);
		db_model->addTable(table_b);

		QVERIFY(model_wgt.getSceneForObject(table_a) != model_wgt.getSceneForObject(table_b));

		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
		db_model->addRelationship(rel);

		QVERIFY2(rel->getOverlyingObject() == nullptr, "cross-scene relationship must not get a RelationshipView");

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject()),
									 *table_b_view = dynamic_cast<BaseTableView *>(table_b->getOverlyingObject());

		QCOMPARE(table_a_view->getConnectRelsCount(), 0);
		QCOMPARE(table_b_view->getConnectRelsCount(), 0);
		QCOMPARE(table_a_view->getExternalRelsCount(), 1);
		QCOMPARE(table_b_view->getExternalRelsCount(), 1);

		QVERIFY(table_a_view->getRelMarkerItem() != nullptr);
		QVERIFY(table_b_view->getRelMarkerItem() != nullptr);
		QCOMPARE(table_a_view->getRelMarkerItem()->getCrossRelsCount(), 1);
		QCOMPARE(table_b_view->getRelMarkerItem()->getCrossRelsCount(), 1);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Unlike schema-segmentation mode -- where a scene is destroyed because its owning Schema
was removed -- a threshold-segmentation scene has no owning object whose removal could trigger
destruction. Emptying every table out of a scene by removal must leave the scene itself untouched:
still present in the collection, never merged into another one or destroyed. */
void ModelWidgetTest::thresholdModeDoesNotRebalanceEmptiedScenes()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(public_sch != nullptr);

		std::vector<Table *> tables;

		//Fills the first scene exactly to the threshold, which also opens a second, still-empty scene
		for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
		{
			Table *table = new Table;
			table->setName(QString("table_%1").arg(i));
			table->setSchema(public_sch);
			db_model->addTable(table);
			tables.push_back(table);
		}

		QCOMPARE(model_wgt.getScenes().size(), 2);

		ObjectsScene *first_scene = model_wgt.getScenes().first();
		ObjectsScene *second_scene = model_wgt.getScenes().last();
		QVERIFY(first_scene != second_scene);

		//Empties the first scene entirely by removing every table that landed in it
		for(auto &table : tables)
			db_model->removeObject(table);

		//No automatic merge/destruction: both scenes must still be there, same instances as before
		QCOMPARE(model_wgt.getScenes().size(), 2);
		QVERIFY(model_wgt.getScenes().contains(first_scene));
		QVERIFY(model_wgt.getScenes().contains(second_scene));

		//The emptied scene keeps accepting new objects normally, it's just not the routing target
		//anymore -- the counter only ever appends to the last scene, never reuses an earlier one
		Table *new_table = new Table;
		new_table->setName("table_after_removal");
		new_table->setSchema(public_sch);
		db_model->addTable(new_table);

		QCOMPARE(model_wgt.getSceneForObject(new_table), second_scene);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Neither segmented mode instantiates a SchemaView -- not schema-segmentation (where the
rectangle would just mirror the scene it's alone in) nor threshold (where it can't even be drawn
correctly, since a schema's children may be split across scenes). The gate lives entirely in
ModelWidget::handleObjectAddition(); Schema::isRectVisible() itself is untouched by segmentation
mode, so the setting survives a later switch back to NoSegmentation. */
void ModelWidgetTest::segmentedModesNeverCreateSchemaRectangles()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		schema_a->setRectVisible(true);
		db_model->addSchema(schema_a);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_a);
		db_model->addTable(table_a);

		//The schema is still routed to its own scene -- only the rectangle item itself is skipped
		QVERIFY(model_wgt.getSchemaScene(schema_a) != nullptr);
		QVERIFY(schema_a->getOverlyingObject() == nullptr);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(public_sch != nullptr);

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		public_sch->setRectVisible(true);

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(public_sch);
		db_model->addTable(table_b);

		QVERIFY(public_sch->getOverlyingObject() == nullptr);

		/* The flag itself was never touched by segmentation mode -- switching back to NoSegmentation
		must not have lost either schema's rect-visible setting */
		db_model->setSegmentationMode(DatabaseModel::NoSegmentation);
		QVERIFY(schema_a->isRectVisible());
		QVERIFY(public_sch->isRectVisible());
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief ModelWidget::setPendingSegmentationMode()/setPendingSceneThreshold() (the slots the
SceneInfoWidget's segmentation combo/threshold spinbox forward user edits to) must only ever touch
DatabaseModel's saved (to-be-persisted) fields -- the active ones governing this session's routing
stay put until the model is actually reloaded, at which point the previously-saved values become
the new active ones. */
void ModelWidgetTest::pendingSegmentationChangesDoNotApplyUntilReload()
{
	const auto alert = GeneralConfigWidget::getConfigurationParam(Attributes::Configuration, Attributes::AlertSaveReloadModel);
	GeneralConfigWidget::appendConfigurationSection(Attributes::Configuration, {{Attributes::AlertSaveReloadModel, Attributes::False}});
	const auto restore_alert = qScopeGuard([&] {
		GeneralConfigWidget::appendConfigurationSection(Attributes::Configuration, {{Attributes::AlertSaveReloadModel, alert}});
	});
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_pending_seg.dbm");

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(true);

			QCOMPARE(db_model->getSegmentationMode(), DatabaseModel::NoSegmentation);

			model_wgt.setModified(false);
			model_wgt.setPendingSegmentationMode(DatabaseModel::SegByThreshold);
			model_wgt.setPendingSceneThreshold(321);

			//Editing the pending fields must not touch the active session's behavior
			QCOMPARE(db_model->getSegmentationMode(), DatabaseModel::NoSegmentation);
			QCOMPARE(db_model->getSavedSegmentationMode(), DatabaseModel::SegByThreshold);
			QCOMPARE(db_model->getSavedSegThreshold(), 321u);
			QVERIFY(model_wgt.isModified());

			db_model->saveModel(tmp_file, SchemaParser::XmlCode);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			//Reloading is what finally makes the previously-saved values become active
			QCOMPARE(db_model->getSegmentationMode(), DatabaseModel::SegByThreshold);
			QCOMPARE(db_model->getSegThreshold(), 321u);
			QCOMPARE(db_model->getSavedSegmentationMode(), DatabaseModel::SegByThreshold);
			QCOMPARE(db_model->getSavedSegThreshold(), 321u);
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Regression test for two bugs found by the user in schema-segmentation mode:
(1) SceneInfoWidget's scenes_cmb never refreshed the scene name for whichever schema was the last
one processed with no later scene-list-changing event afterward -- typically pg_catalog, since
addScene() emits s_scenesListChanged() before ModelWidget::handleObjectAddition() finishes mapping
the new schema into schema_scenes, and nothing re-emitted afterward once that mapping was complete.
(2) Renaming a schema had no path to the combo at all -- schema-segmentation mode no longer creates
a SchemaView, which used to be what reacted to Schema::s_objectModified(); and even after hooking
ModelWidget up to that same signal, DatabaseModel::validateSchemaRenaming() -- the single choke
point ObjectRenameWidget/SchemaWidget/undo-redo all route a schema rename through -- never actually
called setModified() on the schema itself, only on its children, so the signal never fired. */
void ModelWidgetTest::schemaSegmentationScenesComboStaysInSyncWithSchemaNames()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);

		QStringList last_names;
		int emit_count = 0;

		connect(&model_wgt, &ModelWidget::s_scenesListChanged, [&](){
			last_names = model_wgt.getSceneNames();
			emit_count++;
		});

		//pg_catalog ends up the only (and therefore last) schema created here -- no schema is
		//added afterward whose own scene-list-changing event could incidentally fix a stale entry
		db_model->createSystemObjects(false);

		QVERIFY(emit_count > 0);
		QCOMPARE(last_names, QStringList{ "pg_catalog" });

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		db_model->addSchema(schema_a);

		QCOMPARE(last_names, (QStringList{ "pg_catalog", "schema_a" }));

		int emit_count_before_rename = emit_count;

		/* Mirrors the real rename path: ObjectRenameWidget, SchemaWidget and OperationList's
		 * undo/redo of a schema rename all call setName() followed by validateSchemaRenaming() --
		 * setName() alone never emits s_objectModified() */
		QString prev_name = schema_a->getName();
		schema_a->setName("schema_b");
		db_model->validateSchemaRenaming(schema_a, prev_name);

		QVERIFY2(emit_count > emit_count_before_rename, "renaming a schema must refresh the scenes combo");
		QCOMPARE(last_names, (QStringList{ "pg_catalog", "schema_b" }));
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Regression test for a deeper consequence of the pg_catalog-scene bug: createSystemObjects()
always creates pg_catalog before ModelWidget::loadModel() has read the file's persisted seg-mode
attribute (that only happens inside DatabaseModel::loadModel(), called from within
ModelWidget::loadModel()) -- so pg_catalog's own Schema object is routed while segmentation mode still
reads as NoSegmentation. If it has any children of its own (reverse-engineered tables, rare but
possible), those are parsed later, once the mode is genuinely SegBySchema, and must still find
pg_catalog's scene via getSchemaScene() -- otherwise each one falls through its own safety net and
lands in its own separate orphan scene instead of sharing pg_catalog's. */
void ModelWidgetTest::pgCatalogChildrenShareItsSceneAfterSchemaSegmentedReload()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_pg_catalog_scene.dbm");

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegBySchema);
			db_model->setSavedSegmentationMode(DatabaseModel::SegBySchema);

			db_model->createSystemObjects(true);

			Schema *pg_catalog = dynamic_cast<Schema *>(db_model->getObject("pg_catalog", ObjectType::Schema));
			QVERIFY(pg_catalog != nullptr);

			//Stand-in for a reverse-engineered table living directly in pg_catalog
			Table *table = new Table;
			table->setName("pg_class_stub");
			table->setSchema(pg_catalog);
			db_model->addTable(table);

			db_model->saveModel(tmp_file, SchemaParser::XmlCode);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			//Mirrors MainWindow::addModel()'s real ordering: system objects (pg_catalog included)
			//are created before the file's own seg-mode attribute is read by loadModel() below
			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			QCOMPARE(db_model->getSegmentationMode(), DatabaseModel::SegBySchema);

			Schema *pg_catalog = dynamic_cast<Schema *>(db_model->getObject("pg_catalog", ObjectType::Schema));
			QVERIFY(pg_catalog != nullptr);

			ObjectsScene *pg_catalog_scene = model_wgt.getSchemaScene(pg_catalog);
			QVERIFY(pg_catalog_scene != nullptr);
			QVERIFY(model_wgt.getSceneNames().contains("pg_catalog"));

			Table *table = dynamic_cast<Table *>(db_model->getObject("pg_class_stub", ObjectType::Table));
			QVERIFY(table != nullptr);

			//The table must share pg_catalog's scene, not fall through to its own orphan scene
			QCOMPARE(model_wgt.getSceneForObject(table), pg_catalog_scene);
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Regression test for subtask 3.0: ModelWidget::adjustSceneRect(true) (called once at the end
of loadModel()) only ever touched the active scene -- every other scene kept the tiny default rect
from ObjectsScene's constructor, confirmed wrong by manual testing once the model had more than one
scene. adjustAllScenesRects() must give every scene, active or not, a rect that actually bounds its
own items. */
void ModelWidgetTest::nonActiveSceneRectsMatchTheirItemsAfterReload()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_scene_rects.dbm");

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegBySchema);
			db_model->setSavedSegmentationMode(DatabaseModel::SegBySchema);
			db_model->createSystemObjects(true);

			Schema *schema_a = new Schema;
			schema_a->setName("schema_a");
			db_model->addSchema(schema_a);

			//Placed far from the origin -- the pre-fix default rect (anchored near (0,0)) would never contain it
			Table *table_a = new Table;
			table_a->setName("table_a");
			table_a->setSchema(schema_a);
			table_a->setPosition(QPointF(2000, 2000));
			db_model->addTable(table_a);

			db_model->saveModel(tmp_file, SchemaParser::XmlCode);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			//public's scene is the one explicitly activated during load (see handleObjectAddition()),
			//so schema_a's scene is guaranteed to be a non-active one here
			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			Schema *schema_a = dynamic_cast<Schema *>(db_model->getObject("schema_a", ObjectType::Schema));
			QVERIFY(schema_a != nullptr);

			ObjectsScene *schema_a_scene = model_wgt.getSchemaScene(schema_a);
			QVERIFY(schema_a_scene != nullptr);
			QVERIFY(schema_a_scene != model_wgt.getScene());

			Table *table_a = dynamic_cast<Table *>(db_model->getObject("table_a", ObjectType::Table));
			QVERIFY(table_a != nullptr);

			BaseTableView *table_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());
			QVERIFY(table_view != nullptr);

			QVERIFY2(schema_a_scene->sceneRect().contains(table_view->sceneBoundingRect()),
					"a non-active scene's rect must actually bound its own items after reload");
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Regression test for subtask 3.0: the model's legacy scene-rect attribute must reflect the
union of every scene's rect, written only when the model is actually saved -- not reactively whenever
any single scene resizes. Before the fix, ObjectsScene::s_sceneRectChanged's handler (wired in
ModelWidget::addScene()) called db_model->setSceneRect() with just that one scene's rect on every
resize, silently corrupting the union with whichever scene last changed. */
void ModelWidgetTest::savingWritesLegacySceneRectAsUnionOfAllScenes()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_scene_rect_union.dbm");

	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		db_model->addSchema(schema_a);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_a);
		table_a->setPosition(QPointF(3000, 3000));
		db_model->addTable(table_a);

		Table *table_public = new Table;
		table_public->setName("table_public");
		table_public->setSchema(dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema)));
		db_model->addTable(table_public);

		model_wgt.saveModel(tmp_file);

		QList<ObjectsScene *> all_scenes = model_wgt.getScenes();
		QVERIFY(all_scenes.size() >= 2);

		QRectF expected_union;

		for(auto &scn : all_scenes)
			expected_union = expected_union.united(scn->sceneRect());

		QCOMPARE(db_model->getSceneRect(), expected_union);

		//A single scene resizing must not reactively overwrite the union with just its own rect
		ObjectsScene *scn = all_scenes.first();
		scn->setSceneRect(scn->sceneRect().adjusted(0, 0, 500, 500));

		QCOMPARE(db_model->getSceneRect(), expected_union);
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Regression test for subtask 3.1: LastScene (the focused scene's index) must round-trip
through save/reload. Unlike segmentation mode/threshold, there's no "active vs. saved" split for it --
focusing a scene is an ordinary runtime action, so whatever is read on load becomes active right away.
This subtask is persistence-only (no ModelWidget wiring yet, that's 3.3), so it's exercised directly
on DatabaseModel. */
void ModelWidgetTest::lastSceneSurvivesSaveAndReload()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_last_scene.dbm");

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(true);
			QCOMPARE(db_model->getLastScene(), 0);

			db_model->setLastScene(2);
			db_model->saveModel(tmp_file, SchemaParser::XmlCode);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			QCOMPARE(db_model->getLastScene(), 2);
		}

		//A file saved without the attribute (pre-3.1) must fall back to 0, not misparse into garbage
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(GlobalAttributes::getSamplesPath() +
													 GlobalAttributes::DirSeparator + QString("demo.dbm"));

			QCOMPARE(db_model->getLastScene(), 0);
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Regression test for subtask 3.2: a non-active scene's persisted rect must be restored as-is
on reload, taking precedence over the itemsBoundingRect() fallback that subtask 3.0 introduced for
scenes with no persisted entry (old file format, or a brand new scene). Sets a deliberately
distinctive rect -- one itemsBoundingRect() would never compute on its own from the table's actual
position -- so a fallback silently kicking in instead of the real persisted value is unambiguous. */
void ModelWidgetTest::perSceneRectsSurviveSaveAndReload()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_per_scene_rects.dbm");

	/* ObjectsScene::setSceneRect() clamps the size up to a page-derived minimum, but never touches
	 * the top-left position -- offsetting the position far from where the table actually sits is
	 * therefore what makes this distinctive regardless of that clamping */
	QPointF distinctive_pos(9000, 9000);
	QRectF expected_rect;

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegBySchema);
			db_model->setSavedSegmentationMode(DatabaseModel::SegBySchema);
			db_model->createSystemObjects(true);

			Schema *schema_a = new Schema;
			schema_a->setName("schema_a");
			db_model->addSchema(schema_a);

			Table *table_a = new Table;
			table_a->setName("table_a");
			table_a->setSchema(schema_a);
			table_a->setPosition(QPointF(50, 50));
			db_model->addTable(table_a);

			ObjectsScene *schema_a_scene = model_wgt.getSchemaScene(schema_a);
			QVERIFY(schema_a_scene != nullptr);
			QVERIFY(schema_a_scene != model_wgt.getScene());
			QVERIFY(schema_a_scene->sceneRect().topLeft() != distinctive_pos);

			schema_a_scene->setSceneRect(QRectF(distinctive_pos, schema_a_scene->sceneRect().size()));
			expected_rect = schema_a_scene->sceneRect();
			QCOMPARE(expected_rect.topLeft(), distinctive_pos);

			model_wgt.saveModel(tmp_file);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			Schema *schema_a = dynamic_cast<Schema *>(db_model->getObject("schema_a", ObjectType::Schema));
			QVERIFY(schema_a != nullptr);

			ObjectsScene *schema_a_scene = model_wgt.getSchemaScene(schema_a);
			QVERIFY(schema_a_scene != nullptr);
			QVERIFY(schema_a_scene != model_wgt.getScene());

			QCOMPARE(schema_a_scene->sceneRect(), expected_rect);
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Regression test for subtask 3.3: ModelWidget::saveLastCanvasPosition()/restoreLastCanvasPosition()
must round-trip which scene was active, not just LastScene's raw XML value (already covered by
lastSceneSurvivesSaveAndReload() at the DatabaseModel level) -- this exercises the actual runtime
wiring, i.e. that restoreLastCanvasPosition() really calls setActiveScene() with the persisted index. */
void ModelWidgetTest::reloadingModelActivatesTheSavedLastScene()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_last_scene_wiring.dbm");
	int expected_idx = -1;

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegBySchema);
			db_model->setSavedSegmentationMode(DatabaseModel::SegBySchema);
			db_model->createSystemObjects(true);

			Schema *schema_a = new Schema;
			schema_a->setName("schema_a");
			db_model->addSchema(schema_a);

			Table *table_a = new Table;
			table_a->setName("table_a");
			table_a->setSchema(schema_a);
			db_model->addTable(table_a);

			ObjectsScene *schema_a_scene = model_wgt.getSchemaScene(schema_a);
			QVERIFY(schema_a_scene != nullptr);

			expected_idx = model_wgt.getScenes().indexOf(schema_a_scene);
			QVERIFY(expected_idx > 0);
			QVERIFY(expected_idx != model_wgt.getActiveSceneIndex());

			model_wgt.setActiveScene(expected_idx);
			QCOMPARE(model_wgt.getActiveSceneIndex(), expected_idx);

			model_wgt.saveModel(tmp_file);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			//loadModel() alone doesn't touch the active scene -- only restoreLastCanvasPosition() does
			model_wgt.restoreLastCanvasPosition();

			QCOMPARE(model_wgt.getActiveSceneIndex(), expected_idx);
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Regression test for subtask 3.4: a LastScene index that no longer maps to an existing
scene -- e.g. the file was hand-edited, or the scene it pointed to was removed after the save that
wrote it -- must fall back to the first available scene, not just silently leave whatever scene
happened to be active after load. Deliberately activates a non-zero scene first, so a no-op
wouldn't be mistaken for the fallback actually firing. */
void ModelWidgetTest::invalidLastSceneFallsBackToFirstScene()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->setSavedSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_a = new Schema;
		schema_a->setName("schema_a");
		db_model->addSchema(schema_a);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_a);
		db_model->addTable(table_a);

		int scene_count = model_wgt.getScenes().size();
		QVERIFY(scene_count > 1);

		model_wgt.setActiveScene(scene_count - 1);
		QCOMPARE(model_wgt.getActiveSceneIndex(), scene_count - 1);

		//Simulates a stale index -- e.g. the scene it pointed to was removed after the save that wrote it
		db_model->setLastScene(scene_count + 5);

		model_wgt.restoreLastCanvasPosition();

		QCOMPARE(model_wgt.getActiveSceneIndex(), 0);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief End-to-end regression test for Fase 3 (subtasks 3.1-3.4 combined): closing, saving and
reopening a schema-segmented model must preserve the focused scene and its zoom, while the schema
segmentation itself reconstructs correctly on load -- exercising the whole chain (LastScene +
per-scene rects + segmentation routing) together rather than each piece in isolation, as the other
Fase 3 tests already do. */
void ModelWidgetTest::fase3EndToEndSchemaSegmentedReloadPreservesFocusAndSegmentation()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_fase3_e2e.dbm");
	double expected_zoom = 0;

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegBySchema);
			db_model->setSavedSegmentationMode(DatabaseModel::SegBySchema);
			db_model->createSystemObjects(true);

			Schema *schema_a = new Schema;
			schema_a->setName("schema_a");
			db_model->addSchema(schema_a);

			Table *table_a = new Table;
			table_a->setName("table_a");
			table_a->setSchema(schema_a);
			db_model->addTable(table_a);

			Schema *schema_b = new Schema;
			schema_b->setName("schema_b");
			db_model->addSchema(schema_b);

			Table *table_b = new Table;
			table_b->setName("table_b");
			table_b->setSchema(schema_b);
			db_model->addTable(table_b);

			ObjectsScene *schema_b_scene = model_wgt.getSchemaScene(schema_b);
			QVERIFY(schema_b_scene != nullptr);

			//Focus a scene that isn't the one made active by default during load (see handleObjectAddition())
			model_wgt.setActiveScene(model_wgt.getScenes().indexOf(schema_b_scene));
			QCOMPARE(model_wgt.getScene(), schema_b_scene);

			model_wgt.applyZoom(0.65);
			expected_zoom = model_wgt.getCurrentZoom();

			model_wgt.saveModel(tmp_file);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			//Mirrors MainWindow::addModel()'s real ordering
			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);
			model_wgt.restoreLastCanvasPosition();

			//Schema segmentation reconstructs correctly on load
			Schema *schema_a = dynamic_cast<Schema *>(db_model->getObject("schema_a", ObjectType::Schema));
			Schema *schema_b = dynamic_cast<Schema *>(db_model->getObject("schema_b", ObjectType::Schema));
			QVERIFY(schema_a != nullptr);
			QVERIFY(schema_b != nullptr);

			ObjectsScene *schema_a_scene = model_wgt.getSchemaScene(schema_a);
			ObjectsScene *schema_b_scene = model_wgt.getSchemaScene(schema_b);
			QVERIFY(schema_a_scene != nullptr);
			QVERIFY(schema_b_scene != nullptr);
			QVERIFY(schema_a_scene != schema_b_scene);

			Table *table_a = dynamic_cast<Table *>(db_model->getObject("table_a", ObjectType::Table));
			Table *table_b = dynamic_cast<Table *>(db_model->getObject("table_b", ObjectType::Table));
			QVERIFY(table_a != nullptr);
			QVERIFY(table_b != nullptr);
			QCOMPARE(model_wgt.getSceneForObject(table_a), schema_a_scene);
			QCOMPARE(model_wgt.getSceneForObject(table_b), schema_b_scene);

			//Focused scene preserved
			QCOMPARE(model_wgt.getScene(), schema_b_scene);

			//Zoom of that scene preserved
			QCOMPARE(model_wgt.getCurrentZoom(), expected_zoom);
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Backward-compatibility regression test for Fase 3, explicitly requested by the user:
opening a .dbm saved by a version prior to this feature -- only the legacy scene-rect attribute,
no <scenes> and no last-scene -- must keep working exactly as before. rentacar.dbm (a real sample,
predating both subtasks 2.2/3.2) is used as-is rather than a synthetic fixture, so this exercises
the actual old file format instead of a hand-built approximation of it. */
void ModelWidgetTest::legacyFileWithOnlyLegacySceneRectLoadsWithoutError()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->createSystemObjects(false);
		model_wgt.loadModel(GlobalAttributes::getSamplesPath() +
												 GlobalAttributes::DirSeparator + QString("rentacar.dbm"));

		//No seg-mode/scenes/last-scene attributes in the file -- everything falls back to defaults
		QCOMPARE(db_model->getSegmentationMode(), DatabaseModel::NoSegmentation);
		QCOMPARE(db_model->getSceneRects().size(), 0);
		QCOMPARE(db_model->getLastScene(), 0);

		//A single scene in NoSegmentation mode -- its rect must come from the legacy scene-rect
		//attribute (read by DatabaseModel::loadModel() the same way it always has), not an empty
		//default rect, and with no attempt to redistribute that legacy value across scenes
		QCOMPARE(model_wgt.getScenes().size(), 1);
		QVERIFY(!model_wgt.getScene()->sceneRect().isEmpty());

		model_wgt.restoreLastCanvasPosition();
		QCOMPARE(model_wgt.getActiveSceneIndex(), 0);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Regression test for a bug found by the user: pg_catalog is always the first schema
created (createSystemObjects(), before any scene exists and before the file's own seg-mode is
known), so it always falls through handleObjectAddition()'s safety net and gets registered in
schema_scenes -- regardless of what segmentation mode the model actually ends up in. getSceneNames()
used to trust that map unconditionally, so the single scene in NoSegmentation mode (and the first
scene in SegByThreshold mode) ended up displayed as "pg_catalog" instead of the generic name those
modes are supposed to use. Only SegBySchema mode is supposed to name scenes after schemas. */
void ModelWidgetTest::pgCatalogNeverNamesTheSceneOutsideOfSchemaSegmentation()
{
	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			//Mirrors MainWindow::addModel()'s ordering for an existing file (create_public=false) --
			//pg_catalog ends up the only schema created before the mode is known, same as the user's report
			db_model->createSystemObjects(false);

			QCOMPARE(db_model->getSegmentationMode(), DatabaseModel::NoSegmentation);
			QCOMPARE(model_wgt.getSceneNames(), QStringList{ "Default scene" });
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
			db_model->createSystemObjects(false);

			QCOMPARE(model_wgt.getSceneNames(), QStringList{ "Scene 1" });
		}

		//Sanity check: SegBySchema must keep naming scenes after their schema, unaffected by the fix above
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegBySchema);
			db_model->createSystemObjects(false);

			QVERIFY(model_wgt.getSceneNames().contains("pg_catalog"));
		}
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Fase 4, subtarefa 4.1 -- dedicated regression test for cascade schema removal, covering
the three points flagged in the plan's risk section together: a schema with cross-scene children
(a relationship whose partner lives in another scene, so it's a relationship marker rather than a real
RelationshipView), removing the schema whose scene is the currently focused one (so
ModelWidget::removeScene() has to switch the viewport away before the scene is destroyed), and a
full undo of the whole cascade chain. Cascade removal itself is driven directly against
DatabaseModel/OperationList here, the same way every other undo/redo test in this file does,
because ModelWidget::removeObjects(true) is the interactive action bound to a menu entry and pops a
confirmation Messagebox -- unusable from an automated test. */
void ModelWidgetTest::cascadeRemovalOfFocusedSchemaWithCrossSceneChildrenDestroysSceneAndUndoRestoresIt()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		//This test exercises schema-segmentation specifically -- opt in explicitly, it's no longer the default
		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		OperationList *op_list = model_wgt.getOperationList();

		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_doomed = new Schema;
		schema_doomed->setName("schema_doomed");
		db_model->addSchema(schema_doomed);

		Table *table_pub = new Table;
		table_pub->setName("table_pub");
		table_pub->setSchema(schema_pub);

		Column *col_pub = new Column;
		col_pub->setName("id");
		col_pub->setType(PgSqlType("serial"));
		table_pub->addColumn(col_pub);

		Constraint *pk_pub = new Constraint;
		pk_pub->setName("table_pub_pk");
		pk_pub->setConstraintType(ConstraintType::PrimaryKey);
		pk_pub->addColumn(table_pub->getColumn("id"), Constraint::SourceCols);
		table_pub->addConstraint(pk_pub);

		Table *table_doomed = new Table;
		table_doomed->setName("table_doomed");
		table_doomed->setSchema(schema_doomed);

		db_model->addTable(table_pub);
		db_model->addTable(table_doomed);

		//Cross-scene child of schema_doomed: table_pub stays in the public scene, so this relationship
		//never gets a RelationshipView, only relationship markers on both partners. table_pub is the "1"
		//side (it's the one with a primary key), table_doomed the "n" side.
		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_pub, table_doomed);
		db_model->addRelationship(rel);

		ObjectsScene *scene_pub = model_wgt.getSceneForObject(table_pub);
		ObjectsScene *scene_doomed = model_wgt.getSchemaScene(schema_doomed);

		QVERIFY(scene_pub != nullptr);
		QVERIFY(scene_doomed != nullptr);
		QVERIFY(scene_pub != scene_doomed);
		QVERIFY2(rel->getOverlyingObject() == nullptr, "cross-scene relationship must not get a real RelationshipView");

		//Three scenes exist at this point: public, pg_catalog (createSystemObjects(true) always creates
		//it too) and schema_doomed
		QCOMPARE(model_wgt.getScenes().size(), 3);

		BaseTableView *table_pub_view = dynamic_cast<BaseTableView *>(table_pub->getOverlyingObject());
		QCOMPARE(table_pub_view->getExternalRelsCount(), 1);
		QVERIFY(table_pub_view->getRelMarkerItem() != nullptr);

		//Focus the scene about to be destroyed -- removeScene() must reroute the viewport away from it
		int scene_doomed_idx = model_wgt.getScenes().indexOf(scene_doomed);
		model_wgt.setActiveScene(scene_doomed_idx);
		QCOMPARE(model_wgt.getScenes().at(model_wgt.getActiveSceneIndex()), scene_doomed);

		/* Cascade removal, leaf to root, mirroring the order ModelWidget::removeObjects(true) itself
		 * removes objects in -- the interactive action isn't used directly here since it pops a
		 * confirmation Messagebox that would block the test */
		op_list->startOperationChain();

		int rel_idx = db_model->getObjectIndex(rel);
		db_model->removeObject(rel, rel_idx);
		op_list->registerObject(rel, Operation::ObjRemoved, rel_idx);

		int table_doomed_idx = db_model->getObjectIndex(table_doomed);
		db_model->removeObject(table_doomed, table_doomed_idx);
		op_list->registerObject(table_doomed, Operation::ObjRemoved, table_doomed_idx);

		int schema_doomed_idx = db_model->getObjectIndex(schema_doomed);
		db_model->removeObject(schema_doomed, schema_doomed_idx);
		op_list->registerObject(schema_doomed, Operation::ObjRemoved, schema_doomed_idx);

		op_list->finishOperationChain();

		//scene_doomed must be gone (public and pg_catalog's scenes remain), and the viewport must have
		//moved off it onto whatever scene remains
		QCOMPARE(model_wgt.getScenes().size(), 2);
		QVERIFY(!model_wgt.getScenes().contains(scene_doomed));
		QCOMPARE(model_wgt.getScenes().at(model_wgt.getActiveSceneIndex()), scene_pub);

		//The relationship marker on table_pub must be gone too, since its only external relationship was removed
		QCOMPARE(table_pub_view->getExternalRelsCount(), 0);
		QVERIFY(table_pub_view->getRelMarkerItem() == nullptr);

		//Undo the whole cascade chain in one call -- schema, then table, then relationship, in that order
		op_list->undoOperation();

		Schema *restored_schema = dynamic_cast<Schema *>(db_model->getObject("schema_doomed", ObjectType::Schema));
		QVERIFY2(restored_schema != nullptr, "schema_doomed must exist again after undo");

		Table *restored_table = dynamic_cast<Table *>(db_model->getObject("table_doomed", ObjectType::Table));
		QVERIFY2(restored_table != nullptr, "table_doomed must exist again after undo");

		QCOMPARE(model_wgt.getScenes().size(), 3);

		ObjectsScene *restored_scene = model_wgt.getSchemaScene(restored_schema);
		QVERIFY2(restored_scene != nullptr, "schema_doomed's scene must be recreated by undo, routed through the same handleObjectAddition() choke point as any other insertion");
		QCOMPARE(model_wgt.getSceneForObject(restored_table), restored_scene);

		//The relationship is back too, and still cross-scene -- back to a relationship marker, not a real RelationshipView
		QVERIFY2(rel->getOverlyingObject() == nullptr, "relationship must be back as a relationship marker after undo, not a real RelationshipView");
		QCOMPARE(table_pub_view->getExternalRelsCount(), 1);
		QVERIFY(table_pub_view->getRelMarkerItem() != nullptr);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Regression test for the user's real bug report: cascade removal of a schema with
transitively-referenced children (not just direct ones) failed with a chain of RemDirectReference/
RemInderectReference errors, leaving the schema and several of its children behind instead of
removing everything. Root cause was two bugs, fixed in two separate commits: (1)
BaseObject::getLinkedObjects() silently discarded the indirect-links result it had just computed
(baseobjecttest.cpp), and (2) even with that fixed, ModelWidget::removeObjects(true)'s cascade
collection loop called sel_obj->getReferences() with no argument, defaulting to direct-only. This
test exercises the real, interactive ModelWidget::removeObjects(true) slot -- unlike
cascadeRemovalOfFocusedSchemaWithCrossSceneChildrenDestroysSceneAndUndoRestoresIt() above, which
drives DatabaseModel/OperationList directly to get precise control over the undo chain, this one
is specifically about proving the actual user-facing action works, confirmation dialog included.
configurePopupMenu(BaseObject *) is the same call a non-canvas object selection (e.g. a tree-based
object browser) uses to populate selected_objects for a context-menu action without the object
having to be graphically selectable -- schema has no scene item at all in SegBySchema mode. Since
removeObjects() is a private slot, it's invoked here via QMetaObject::invokeMethod(), same as Qt
itself would for any other slot; the confirmation Messagebox it pops (a real, modal QDialog::exec())
is accepted by a QTimer polling for the active modal widget while the call is in flight. */
void ModelWidgetTest::cascadeDeleteThroughRealActionReachesTransitivelyReferencedObjects()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_pub);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk_a = new Constraint;
		pk_a->setName("table_a_pk");
		pk_a->setConstraintType(ConstraintType::PrimaryKey);
		pk_a->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk_a);

		//table_g is schema_b's only direct child; it only references schema_b directly
		Table *table_g = new Table;
		table_g->setName("table_g");
		table_g->setSchema(schema_b);

		db_model->addTable(table_a);
		db_model->addTable(table_g);

		//table_g_copies_table_a references table_g, not schema_b -- two hops away from schema_b,
		//exactly the shape that failed in the user's report
		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_g);
		rel->setName("table_g_copies_table_a");
		db_model->addRelationship(rel);

		QVERIFY(db_model->getObject("schema_b", ObjectType::Schema) != nullptr);
		QVERIFY(db_model->getObject("table_g", ObjectType::Table) != nullptr);

		//Same call a non-canvas object selection uses to populate selected_objects for a context-menu
		//action -- schema_b has no scene item in SegBySchema mode, so it can't be scene-selected.
		//It's a private slot too, so it's invoked the same way removeObjects() is below.
		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(schema_b)));

		//Auto-accepts the confirmation Messagebox(es) removeObjects(true) pops while it's in flight
		QTimer poll_timer;
		poll_timer.setInterval(20);

		QObject::connect(&poll_timer, &QTimer::timeout, [](){
			QDialog *dlg = qobject_cast<QDialog *>(qApp->activeModalWidget());

			if(dlg)
				dlg->accept();
		});

		poll_timer.start();
		QMetaObject::invokeMethod(&model_wgt, "removeObjects", Qt::DirectConnection, Q_ARG(bool, true));
		poll_timer.stop();

		QVERIFY2(db_model->getObject("schema_b", ObjectType::Schema) == nullptr, "schema_b must be gone");
		QVERIFY2(db_model->getObject("table_g", ObjectType::Table) == nullptr, "table_g must be gone too -- cascade must reach it even though it only references table_g, not schema_b, directly");
		QVERIFY2(db_model->getObjectIndex(rel) < 0, "the relationship must be gone as well");
		QVERIFY2(db_model->getObject("table_a", ObjectType::Table) != nullptr, "table_a (schema_b's sibling, unrelated to the cascade) must survive");
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Drives ModelWidget::moveToScene() (subtask 4.2) the same way the real "Move to scene"
context-menu entry would, without reaching into ModelWidget's private QMenu machinery:
configurePopupMenu(BaseObject *) (a private slot, invoked via QMetaObject::invokeMethod --
established technique, see cascadeDeleteThroughRealActionReachesTransitivelyReferencedObjects())
selects the object, then a throwaway QAction carrying the destination scene index in its data() is
connected to the private moveToScene() slot via the old string-based SIGNAL/SLOT macros -- this
bypasses C++ access control exactly like invokeMethod does, but through a real
QAction::trigger()/triggered() emission this time, so sender() inside moveToScene() resolves to a
genuine QAction with valid data(), same as the real menu entry would supply. */
static void triggerMoveToScene(ModelWidget &model_wgt, int dst_idx)
{
	QAction move_action;
	move_action.setData(dst_idx);
	QObject::connect(&move_action, SIGNAL(triggered(bool)), &model_wgt, SLOT(moveToScene()));
	move_action.trigger();
}

/*! \brief Textbox has no schema, so schema-segmentation mode's restriction (a Table/View/
ForeignTable's scene must follow its schema) doesn't apply to it -- user-requested scope
restriction, 2026-09-28: it's the one type moveToScene() lets move freely regardless of
segmentation mode. */
void ModelWidgetTest::moveToSceneMovesTextboxFreelyEvenInSchemaSegmentationMode()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		//Textbox has no schema to route it -- it lands wherever the active scene is (public's, here)
		Textbox *txtbox = new Textbox;
		txtbox->setName("note");
		txtbox->setComment("note text");
		db_model->addTextbox(txtbox);

		ObjectsScene *scene_pub = model_wgt.getSchemaScene(schema_pub);
		ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);

		QVERIFY(scene_pub != nullptr);
		QVERIFY(scene_b != nullptr);
		QCOMPARE(model_wgt.getSceneForObject(txtbox), scene_pub);

		int dst_idx = model_wgt.getScenes().indexOf(scene_b);
		QVERIFY(dst_idx >= 0);

		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(txtbox)));

		triggerMoveToScene(model_wgt, dst_idx);

		QCOMPARE(model_wgt.getSceneForObject(txtbox), scene_b);
		QCOMPARE(txtbox->getSceneIndex(), dst_idx);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief The other half of the same scope restriction: a Table's scene is pinned to its schema in
schema-segmentation mode (handleObjectAddition()), so moving just the table without its schema
would break that invariant -- moveToScene() must silently skip it and surface an alert instead of
moving it. */
void ModelWidgetTest::moveToSceneSkipsTableInSchemaSegmentationModeAndAlerts()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_pub = new Table;
		table_pub->setName("table_pub");
		table_pub->setSchema(schema_pub);
		db_model->addTable(table_pub);

		ObjectsScene *scene_pub = model_wgt.getSchemaScene(schema_pub);
		ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);

		QVERIFY(scene_pub != nullptr);
		QVERIFY(scene_b != nullptr);
		QCOMPARE(model_wgt.getSceneForObject(table_pub), scene_pub);

		int dst_idx = model_wgt.getScenes().indexOf(scene_b);
		QVERIFY(dst_idx >= 0);

		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(table_pub)));

		//Auto-accepts (and records) the alert Messagebox moveToScene() pops when it skips something
		bool alert_seen = false;
		QTimer poll_timer;
		poll_timer.setInterval(20);

		QObject::connect(&poll_timer, &QTimer::timeout, [&alert_seen](){
			QDialog *dlg = qobject_cast<QDialog *>(qApp->activeModalWidget());

			if(dlg)
			{
				alert_seen = true;
				dlg->accept();
			}
		});

		poll_timer.start();
		triggerMoveToScene(model_wgt, dst_idx);
		poll_timer.stop();

		QVERIFY2(alert_seen, "moveToScene() must alert the user that the table was not moved");
		QCOMPARE(model_wgt.getSceneForObject(table_pub), scene_pub);
		QCOMPARE(table_pub->getSceneIndex(), -1);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Threshold-segmentation has no schema/scene coupling at all -- every eligible type
(Table/View/ForeignTable, and Textbox) can move freely, matching the user's own description
("moveToScene se aplica a qualquer objeto gráfico" in this mode). */
void ModelWidgetTest::moveToSceneMovesTableFreelyInThresholdMode()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		std::vector<Table *> tables;

		//Fills the first scene exactly to the threshold, which also opens a second, still-empty scene
		for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
		{
			Table *table = new Table;
			table->setName(QString("table_%1").arg(i));
			table->setSchema(schema_pub);
			db_model->addTable(table);
			tables.push_back(table);
		}

		QCOMPARE(model_wgt.getScenes().size(), 2);

		Table *table_first = tables.front();
		ObjectsScene *scene0 = model_wgt.getScenes().at(0);
		ObjectsScene *scene1 = model_wgt.getScenes().at(1);

		QCOMPARE(model_wgt.getSceneForObject(table_first), scene0);

		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(table_first)));

		triggerMoveToScene(model_wgt, 1);

		QCOMPARE(model_wgt.getSceneForObject(table_first), scene1);
		QCOMPARE(table_first->getSceneIndex(), 1);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief handleObjectSchemaChanged() (extended by subtask 4.2 to also resync scene-index-driven
placement, not just schema-driven) is what makes undo/redo of moveToScene() actually move the view
back -- OperationList::executeOperation() only restores the object's scene_idx attribute, it
never touches the graphical item on its own. */
/*! \brief A Textbox that lands on its scene through the default routing path (never explicitly
moved before) must still carry that scene's index on the model, not just on the view -- otherwise
an operation that snapshots/restores it later (moveToScene()'s undo) captures a stale/absent index
and can't resolve the object back to a real scene, leaving the view stranded wherever it was. */
void ModelWidgetTest::moveToSceneUndoRestoresTextboxToItsOriginScene()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Textbox *txtbox = new Textbox;
		txtbox->setName("note");
		txtbox->setComment("note text");
		db_model->addTextbox(txtbox);

		ObjectsScene *scene_pub = model_wgt.getSchemaScene(schema_pub);
		ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);
		int origin_idx = model_wgt.getScenes().indexOf(scene_pub);
		int dst_idx = model_wgt.getScenes().indexOf(scene_b);

		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(txtbox)));

		triggerMoveToScene(model_wgt, dst_idx);

		QCOMPARE(model_wgt.getSceneForObject(txtbox), scene_b);
		QCOMPARE(txtbox->getSceneIndex(), dst_idx);

		model_wgt.getOperationList()->undoOperation();

		QCOMPARE(txtbox->getSceneIndex(), origin_idx);
		QCOMPARE(model_wgt.getSceneForObject(txtbox), scene_pub);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void ModelWidgetTest::moveToSceneChangeSurvivesUndo()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		std::vector<Table *> tables;

		for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
		{
			Table *table = new Table;
			table->setName(QString("table_%1").arg(i));
			table->setSchema(schema_pub);
			db_model->addTable(table);
			tables.push_back(table);
		}

		QCOMPARE(model_wgt.getScenes().size(), 2);

		Table *table_first = tables.front();
		ObjectsScene *scene0 = model_wgt.getScenes().at(0);
		ObjectsScene *scene1 = model_wgt.getScenes().at(1);

		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(table_first)));

		triggerMoveToScene(model_wgt, 1);

		QCOMPARE(model_wgt.getSceneForObject(table_first), scene1);
		QCOMPARE(table_first->getSceneIndex(), 1);

		model_wgt.getOperationList()->undoOperation();

		QCOMPARE(table_first->getSceneIndex(), 0);
		QCOMPARE(model_wgt.getSceneForObject(table_first), scene0);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief The whole point of extending the persisted Scene attribute to Textbox (user's explicit
choice when this subtask was discussed, over leaving it session-only): a manual scene reassignment
must survive save+reload, the same way it already did for Table/View/ForeignTable since subtask
2.2 -- without it, moveToScene() on a Textbox would silently revert on the next load. */
void ModelWidgetTest::movedTextboxScenePersistsAcrossSaveAndReload()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_textbox_scene.dbm");

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegBySchema);
			db_model->setSavedSegmentationMode(DatabaseModel::SegBySchema);
			db_model->createSystemObjects(true);

			Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
			QVERIFY(schema_pub != nullptr);

			Schema *schema_b = new Schema;
			schema_b->setName("schema_b");
			db_model->addSchema(schema_b);

			Textbox *txtbox = new Textbox;
			txtbox->setName("note");
			txtbox->setComment("note text");
			db_model->addTextbox(txtbox);

			ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);
			QVERIFY(scene_b != nullptr);

			int dst_idx = model_wgt.getScenes().indexOf(scene_b);
			QVERIFY(dst_idx >= 0);

			QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
																 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(txtbox)));

			triggerMoveToScene(model_wgt, dst_idx);

			QCOMPARE(model_wgt.getSceneForObject(txtbox), scene_b);
			QCOMPARE(txtbox->getSceneIndex(), dst_idx);

			model_wgt.saveModel(tmp_file);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			Schema *schema_b = dynamic_cast<Schema *>(db_model->getObject("schema_b", ObjectType::Schema));
			QVERIFY(schema_b != nullptr);

			Textbox *txtbox = dynamic_cast<Textbox *>(db_model->getObject("note", ObjectType::Textbox));
			QVERIFY(txtbox != nullptr);

			ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);
			QVERIFY(scene_b != nullptr);

			QVERIFY2(txtbox->getSceneIndex() >= 0, "textbox's manually-assigned scene index must survive reload");
			QCOMPARE(model_wgt.getSceneForObject(txtbox), scene_b);
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief A moved item keeps its own (x, y) -- the destination scene is an independent canvas with
its own, unrelated bounds, so the item can easily fall outside them and render invisible until
something else happens to touch the scene's rect. relocateTextboxView()/relocateObjectView() must
grow the destination scene's rect to include the item right after placing it there. */
void ModelWidgetTest::moveToSceneAdjustsDestinationSceneRectForTextbox()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Textbox *txtbox = new Textbox;
		txtbox->setName("note");
		txtbox->setComment("note text");
		txtbox->setPosition(QPointF(9000, 9000));
		db_model->addTextbox(txtbox);

		ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);
		QVERIFY(scene_b != nullptr);
		QVERIFY2(!scene_b->sceneRect().contains(txtbox->getPosition()),
						 "schema_b's scene must start out too small to already contain the far-away position");

		int dst_idx = model_wgt.getScenes().indexOf(scene_b);
		QVERIFY(dst_idx >= 0);

		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(txtbox)));

		triggerMoveToScene(model_wgt, dst_idx);

		QGraphicsItem *item = dynamic_cast<QGraphicsItem *>(txtbox->getOverlyingObject());
		QVERIFY(item != nullptr);
		QCOMPARE(item->scene(), scene_b);
		QVERIFY2(scene_b->sceneRect().contains(item->sceneBoundingRect()),
						 "schema_b's scene rect must grow to include the relocated textbox");
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

//Table/View/ForeignTable counterpart of the above, going through relocateObjectView() instead of
//relocateTextboxView() -- the same gap affected both, since neither called adjustSceneRect()
void ModelWidgetTest::moveToSceneAdjustsDestinationSceneRectForTable()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		//The view reads its initial on-screen position from the model object at creation time --
		//setting it only takes effect for the far-away check below if done before addTable()
		Table *table_first = new Table;
		table_first->setName("table_0");
		table_first->setSchema(schema_pub);
		table_first->setPosition(QPointF(9000, 9000));
		db_model->addTable(table_first);

		for(unsigned i = 1; i < db_model->getSegThreshold(); i++)
		{
			Table *table = new Table;
			table->setName(QString("table_%1").arg(i));
			table->setSchema(schema_pub);
			db_model->addTable(table);
		}

		QCOMPARE(model_wgt.getScenes().size(), 2);

		ObjectsScene *scene1 = model_wgt.getScenes().at(1);
		QVERIFY2(!scene1->sceneRect().contains(table_first->getPosition()),
						 "the still-empty second scene must start out too small to already contain the far-away position");

		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(table_first)));

		triggerMoveToScene(model_wgt, 1);

		QGraphicsItem *item = dynamic_cast<QGraphicsItem *>(table_first->getOverlyingObject());
		QVERIFY(item != nullptr);
		QCOMPARE(item->scene(), scene1);
		QVERIFY2(scene1->sceneRect().contains(item->sceneBoundingRect()),
						 "the second scene's rect must grow to include the relocated table");
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief A schema's children can be scattered across several scenes in threshold segmentation --
selectSchemaChildren() must reach all of them, not just whichever happen to sit in the active
scene, since it no longer goes through SchemaView (which has no notion of scenes at all). */
void ModelWidgetTest::selectSchemaChildrenSpansMultipleScenesInThresholdMode()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		std::vector<Table *> tables;

		for(unsigned i = 0; i <= db_model->getSegThreshold(); i++)
		{
			Table *table = new Table;
			table->setName(QString("table_%1").arg(i));
			table->setSchema(schema_pub);
			db_model->addTable(table);
			tables.push_back(table);
		}

		QCOMPARE(model_wgt.getScenes().size(), 2);

		//The last table, inserted after the threshold was crossed, must have landed in the second scene
		BaseObjectView *last_view = dynamic_cast<BaseObjectView *>(tables.back()->getOverlyingObject());
		QVERIFY(last_view != nullptr);
		QCOMPARE(last_view->scene(), model_wgt.getScenes().at(1));

		QAction sel_action;
		sel_action.setData(QVariant::fromValue(static_cast<void *>(dynamic_cast<BaseObject *>(schema_pub))));
		QObject::connect(&sel_action, SIGNAL(triggered(bool)), &model_wgt, SLOT(selectSchemaChildren()));
		sel_action.trigger();

		QCOMPARE(model_wgt.getSelectedObjects().size(), tables.size());

		for(auto &table : tables)
		{
			BaseObjectView *view = dynamic_cast<BaseObjectView *>(table->getOverlyingObject());
			QVERIFY(view != nullptr);
			QVERIFY2(view->isSelected(), table->getName().toStdString().c_str());
		}
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Selection now spans every scene at once -- switching the active scene must leave a
previously-selected object (in a scene that just became inactive) still selected. */
void ModelWidgetTest::switchingActiveSceneNoLongerClearsSelection()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_pub = new Table;
		table_pub->setName("table_pub");
		table_pub->setSchema(schema_pub);
		db_model->addTable(table_pub);

		int idx_pub = model_wgt.getScenes().indexOf(model_wgt.getSchemaScene(schema_pub));
		int idx_b = model_wgt.getScenes().indexOf(model_wgt.getSchemaScene(schema_b));

		BaseObjectView *view_pub = dynamic_cast<BaseObjectView *>(table_pub->getOverlyingObject());
		QVERIFY(view_pub != nullptr);

		view_pub->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);
		QCOMPARE(model_wgt.getSelectedObjects().size(), size_t(1));

		model_wgt.setActiveScene(idx_b);

		QVERIFY2(view_pub->isSelected(), "switching scenes must not clear a selection made in the scene left behind");
		QCOMPARE(model_wgt.getSelectedObjects().size(), size_t(1));
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Dragging is a mouse gesture that only ever happens in the scene currently attached to
the viewport -- an object selected in another scene never receives a mouseMoveEvent and never
actually moves, so it must not be registered on the operation list when the drag ends. */
void ModelWidgetTest::handleObjectsMovementOnlyRegistersObjectsFromTheEmittingScene()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Table *table_scene0 = nullptr;

		for(unsigned i = 0; i <= db_model->getSegThreshold(); i++)
		{
			Table *table = new Table;
			table->setName(QString("table_%1").arg(i));
			table->setSchema(schema_pub);
			db_model->addTable(table);

			if(i == 0)
				table_scene0 = table;
		}

		QCOMPARE(model_wgt.getScenes().size(), 2);

		Table *table_scene1 = dynamic_cast<Table *>(
					db_model->getObject(QString("table_%1").arg(db_model->getSegThreshold()), ObjectType::Table));
		QVERIFY(table_scene1 != nullptr);

		ObjectsScene *scene0 = model_wgt.getScenes().at(0);
		ObjectsScene *scene1 = model_wgt.getScenes().at(1);

		BaseObjectView *view0 = dynamic_cast<BaseObjectView *>(table_scene0->getOverlyingObject());
		BaseObjectView *view1 = dynamic_cast<BaseObjectView *>(table_scene1->getOverlyingObject());

		QVERIFY(view0 != nullptr && view1 != nullptr);
		QCOMPARE(view0->scene(), scene0);
		QCOMPARE(view1->scene(), scene1);

		view0->setSelected(true);
		view1->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);
		QCOMPARE(model_wgt.getSelectedObjects().size(), size_t(2));

		int idx_before = model_wgt.getOperationList()->getCurrentIndex();

		QMetaObject::invokeMethod(&model_wgt, "handleObjectsMovement", Qt::DirectConnection,
															 Q_ARG(ObjectsScene *, scene0), Q_ARG(bool, false));
		QMetaObject::invokeMethod(&model_wgt, "handleObjectsMovement", Qt::DirectConnection,
															 Q_ARG(ObjectsScene *, scene0), Q_ARG(bool, true));

		int idx_after = model_wgt.getOperationList()->getCurrentIndex();

		//Only table_scene0 (the scene that "emitted" the drag) must have been registered -- not table_scene1
		QCOMPARE(idx_after - idx_before, 1);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief A click that resets one scene's own selection (empty area, or a plain click replacing a
previous selection) must clear every other scene's selection too, not just the one that was clicked. */
void ModelWidgetTest::selectionResetInOneSceneClearsEveryOtherScene()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_pub = new Table;
		table_pub->setName("table_pub");
		table_pub->setSchema(schema_pub);
		db_model->addTable(table_pub);

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(schema_b);
		db_model->addTable(table_b);

		BaseObjectView *view_pub = dynamic_cast<BaseObjectView *>(table_pub->getOverlyingObject());
		BaseObjectView *view_b = dynamic_cast<BaseObjectView *>(table_b->getOverlyingObject());
		QVERIFY(view_pub != nullptr && view_b != nullptr);

		view_pub->setSelected(true);
		view_b->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);
		QCOMPARE(model_wgt.getSelectedObjects().size(), size_t(2));

		//Mirrors what ObjectsScene::mousePressEvent() emits when a click resets its own selection
		emit model_wgt.getSceneForObject(table_pub)->s_selectionResetTriggered();

		QVERIFY2(!view_b->isSelected(), "a selection reset in one scene must clear every other scene too");
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief The reset-detection inside ObjectsScene::mousePressEvent() must not be gated on this
scene's own selectedItems() being non-empty -- a scene with nothing selected locally (because the
selection lives entirely in some OTHER scene) still needs a plain click on its empty area to clear
that other scene's selection. A local-only check would never see anything to reset and silently
leave it behind, which is exactly the bug the user found manually. */
void ModelWidgetTest::clickOnEmptySceneWithNothingLocallySelectedStillClearsOtherScenes()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_pub = new Table;
		table_pub->setName("table_pub");
		table_pub->setSchema(schema_pub);
		db_model->addTable(table_pub);

		BaseObjectView *view_pub = dynamic_cast<BaseObjectView *>(table_pub->getOverlyingObject());
		QVERIFY(view_pub != nullptr);

		view_pub->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);
		QCOMPARE(model_wgt.getSelectedObjects().size(), size_t(1));

		//Switches to schema_b's scene, which never had anything selected in it at all
		ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);
		int idx_b = model_wgt.getScenes().indexOf(scene_b);
		model_wgt.setActiveScene(idx_b);

		QVERIFY(scene_b->selectedItems().isEmpty());

		//A plain left click on an empty area of scene_b, delivered the same way Qt would from a real click
		QGraphicsSceneMouseEvent press_event(QEvent::GraphicsSceneMousePress);
		press_event.setScenePos(QPointF(9000, 9000));
		press_event.setButton(Qt::LeftButton);
		press_event.setButtons(Qt::LeftButton);
		QCoreApplication::sendEvent(scene_b, &press_event);

		QVERIFY2(!view_pub->isSelected(),
						 "a reset click on a scene with nothing selected locally must still clear other scenes");
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief "Select all objects of type X" is, by nature, a whole-model operation -- restricting it
to the active scene would silently leave out every table routed to another scene in threshold
segmentation, the same kind of gap selectSchemaChildren() had before it was reformulated. */
void ModelWidgetTest::selectAllObjectsOfTypeSpansMultipleScenes()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		std::vector<Table *> tables;

		for(unsigned i = 0; i <= db_model->getSegThreshold(); i++)
		{
			Table *table = new Table;
			table->setName(QString("table_%1").arg(i));
			table->setSchema(schema_pub);
			db_model->addTable(table);
			tables.push_back(table);
		}

		QCOMPARE(model_wgt.getScenes().size(), 2);

		BaseObjectView *last_view = dynamic_cast<BaseObjectView *>(tables.back()->getOverlyingObject());
		QVERIFY(last_view != nullptr);
		QCOMPARE(last_view->scene(), model_wgt.getScenes().at(1));

		QAction sel_action;
		sel_action.setData(static_cast<unsigned>(ObjectType::Table));
		QObject::connect(&sel_action, SIGNAL(triggered(bool)), &model_wgt, SLOT(selectAllObjects()));
		sel_action.trigger();

		QCOMPARE(model_wgt.getSelectedObjects().size(), tables.size());

		for(auto &table : tables)
		{
			BaseObjectView *view = dynamic_cast<BaseObjectView *>(table->getOverlyingObject());
			QVERIFY(view != nullptr);
			QVERIFY2(view->isSelected(), table->getName().toStdString().c_str());
		}
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Regression test for a bug the user found manually: with a single table selected,
triggering "New > Relationship > 1:N" and then clicking a second table on canvas opens the
relationship form through ModelWidget::configureObjectSelection()'s blockSignals(true)/
showObjectForm()/blockSignals(false) window. Canceling that form left both tables visually
deselected but ModelWidget::selected_objects (feeding SceneInfoWidget) stale with both tables --
the resync used to rely on a selection-changed signal that window silences. */
void ModelWidgetTest::cancelingRelationshipCreationClearsLogicalSelectionToo()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::NoSegmentation);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_pub);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(schema_pub);

		db_model->addTable(table_a);
		db_model->addTable(table_b);

		BaseObjectView *view_a = dynamic_cast<BaseObjectView *>(table_a->getOverlyingObject());
		BaseObjectView *view_b = dynamic_cast<BaseObjectView *>(table_b->getOverlyingObject());
		QVERIFY(view_a != nullptr && view_b != nullptr);

		//Only table_a is selected when the user triggers "New > Relationship > 1:N"
		view_a->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);
		QCOMPARE(model_wgt.getSelectedObjects().size(), size_t(1));

		//Mirrors triggering the "1:N" action from the "New > Relationship" submenu (addNewObject())
		QAction rel_action;
		rel_action.setData(static_cast<unsigned>(ObjectType::Relationship) +
												static_cast<unsigned>(BaseRelationship::Relationship1n));
		QObject::connect(&rel_action, SIGNAL(triggered(bool)), &model_wgt, SLOT(addNewObject()));
		rel_action.trigger();

		//Auto-cancels the relationship form (Esc/Cancel) as soon as it appears
		QTimer poll_timer;
		poll_timer.setInterval(20);

		QObject::connect(&poll_timer, &QTimer::timeout, [](){
			QDialog *dlg = qobject_cast<QDialog *>(qApp->activeModalWidget());

			if(dlg)
				dlg->reject();
		});

		poll_timer.start();

		//Picking the second table on canvas -- same signal chain a real click on it would go through
		view_b->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);

		poll_timer.stop();

		QVERIFY2(!view_a->isSelected(), "table_a must end up visually deselected after the cancel");
		QVERIFY2(!view_b->isSelected(), "table_b must end up visually deselected after the cancel");
		QVERIFY2(model_wgt.getSelectedObjects().empty(),
						 "canceling relationship creation must clear the logical selection too, not just the visual one");
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Subtask 4.3 (deferred, then judged unnecessary once 4.4 shipped): pre-selecting both
tables across scenes -- Ctrl+click, switching scenes freely in between -- and triggering "New >
Relationship" already works with no scene awareness at all, since addNewObject()/showObjectForm()
only ever look at selected_objects[0]/[1]. The one gesture that still can't survive a scene switch
is the interactive line tool (click table A, drag/click table B): rel_line lives in the old
ObjectsScene and only that scene gets mouse events while attached to the viewport, so switching
scenes mid-gesture must cancel it instead of leaving it stuck pointing at an unreachable table. */
void ModelWidgetTest::switchingSceneMidRelationshipLineToolCancelsIt()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		Schema *schema_b = new Schema;
		schema_b->setName("schema_b");
		db_model->addSchema(schema_b);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(schema_pub);
		db_model->addTable(table_a);

		BaseObjectView *view_a = dynamic_cast<BaseObjectView *>(table_a->getOverlyingObject());
		QVERIFY(view_a != nullptr);

		//Only table_a is selected when the user triggers "New > Relationship > 1:N"
		view_a->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);
		QCOMPARE(model_wgt.getSelectedObjects().size(), size_t(1));

		//Mirrors triggering the "1:N" action from the "New > Relationship" submenu (addNewObject())
		QAction rel_action;
		rel_action.setData(static_cast<unsigned>(ObjectType::Relationship) +
												static_cast<unsigned>(BaseRelationship::Relationship1n));
		QObject::connect(&rel_action, SIGNAL(triggered(bool)), &model_wgt, SLOT(addNewObject()));
		rel_action.trigger();

		ObjectsScene *scene_pub = model_wgt.getSceneForObject(table_a);
		QVERIFY(scene_pub != nullptr);
		QVERIFY2(scene_pub->isRelationshipLineVisible(),
						 "the preview line must be showing after picking table_a as the source");

		//User switches scenes mid-gesture, before clicking a second table
		ObjectsScene *scene_b = model_wgt.getSchemaScene(schema_b);
		int idx_b = model_wgt.getScenes().indexOf(scene_b);
		model_wgt.setActiveScene(idx_b);

		QVERIFY2(!scene_pub->isRelationshipLineVisible(),
						 "switching scenes mid-gesture must cancel the pending relationship-line tool");
		QCOMPARE(model_wgt.getViewport()->cursor().shape(), Qt::ArrowCursor);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief User-requested invariant: a relationship marker's selection must be exclusive -- selecting one
must clear any regular object selection, and only one rel_marker may be selected at a time (no mixed
selection of tables/relationships/rel_markers). Covers RelMarkerItem::itemChange()'s side of the rule. */
void ModelWidgetTest::selectingARelMarkerClearsObjectSelectionAndOtherRelMarkers()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(public_sch != nullptr);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(public_sch);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);

		db_model->addTable(table_a);

		//Fill up the first scene so table_b lands in a freshly-opened second one
		for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
		{
			Table *filler = new Table;
			filler->setName(QString("filler_%1").arg(i));
			filler->setSchema(public_sch);
			db_model->addTable(filler);
		}

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(public_sch);
		db_model->addTable(table_b);

		QVERIFY(model_wgt.getSceneForObject(table_a) != model_wgt.getSceneForObject(table_b));

		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
		db_model->addRelationship(rel);

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject()),
									 *table_b_view = dynamic_cast<BaseTableView *>(table_b->getOverlyingObject());

		QVERIFY(table_a_view->getRelMarkerItem() != nullptr);
		QVERIFY(table_b_view->getRelMarkerItem() != nullptr);

		Table *filler_0 = dynamic_cast<Table *>(db_model->getObject("filler_0", ObjectType::Table));
		BaseObjectView *filler_view = dynamic_cast<BaseObjectView *>(filler_0->getOverlyingObject());
		QVERIFY(filler_view != nullptr);

		//Selects a regular object first, in the same scene table_a's relationship marker lives in
		filler_view->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);
		QCOMPARE(model_wgt.getSelectedObjects().size(), size_t(1));

		//Selects table_a's relationship marker
		table_a_view->getRelMarkerItem()->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);

		QVERIFY2(!filler_view->isSelected(), "selecting a relationship marker must clear the regular object selection");
		QVERIFY2(model_wgt.getSelectedObjects().empty(),
						 "selecting a relationship marker must clear ModelWidget::selected_objects too");
		QVERIFY2(table_a_view->getRelMarkerItem()->isSelected(), "the clicked relationship marker must remain selected");

		//Selects table_b's relationship marker (a different scene) -- only one relationship marker may stay selected
		table_b_view->getRelMarkerItem()->setSelected(true);

		QVERIFY2(!table_a_view->getRelMarkerItem()->isSelected(), "selecting a second relationship marker must deselect the first one");
		QVERIFY2(table_b_view->getRelMarkerItem()->isSelected(), "the newly selected relationship marker must remain selected");
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief The opposite direction of the same invariant: selecting a regular object must clear any
relationship marker currently selected, even one sitting in a different scene (selection has spanned every
scene since 4.4, so the rel_marker can outlive the scene that held it losing focus). Covers
ModelWidget::configureObjectSelection()'s side of the rule. */
void ModelWidgetTest::selectingARegularObjectClearsAnySelectedRelMarker()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(public_sch != nullptr);

		Table *table_a = new Table;
		table_a->setName("table_a");
		table_a->setSchema(public_sch);

		Column *col_a = new Column;
		col_a->setName("id");
		col_a->setType(PgSqlType("serial"));
		table_a->addColumn(col_a);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);

		db_model->addTable(table_a);

		for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
		{
			Table *filler = new Table;
			filler->setName(QString("filler_%1").arg(i));
			filler->setSchema(public_sch);
			db_model->addTable(filler);
		}

		Table *table_b = new Table;
		table_b->setName("table_b");
		table_b->setSchema(public_sch);
		db_model->addTable(table_b);

		QVERIFY(model_wgt.getSceneForObject(table_a) != model_wgt.getSceneForObject(table_b));

		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
		db_model->addRelationship(rel);

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject()),
									 *table_b_view = dynamic_cast<BaseTableView *>(table_b->getOverlyingObject());

		QVERIFY(table_a_view->getRelMarkerItem() != nullptr);

		table_a_view->getRelMarkerItem()->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);
		QVERIFY(table_a_view->getRelMarkerItem()->isSelected());

		//table_b lives in a different scene than table_a's relationship marker
		table_b_view->setSelected(true);
		QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);

		QVERIFY2(!table_a_view->getRelMarkerItem()->isSelected(),
						 "selecting a regular object in another scene must still clear a selected relationship marker");
		QCOMPARE(model_wgt.getSelectedObjects().size(), size_t(1));
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief User-reported bug: dragging a relationship marker to a custom position and saving the model
doesn't restore that position on reload. */
void ModelWidgetTest::relMarkerCustomPositionSurvivesSaveAndReload()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_rel_marker_pos.dbm");

	try
	{
		QPointF saved_pos;

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
			db_model->setSavedSegmentationMode(DatabaseModel::SegByThreshold);
			db_model->createSystemObjects(true);

			Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
			QVERIFY(public_sch != nullptr);

			Table *table_a = new Table;
			table_a->setName("table_a");
			table_a->setSchema(public_sch);

			Column *col_a = new Column;
			col_a->setName("id");
			col_a->setType(PgSqlType("serial"));
			table_a->addColumn(col_a);

			Constraint *pk = new Constraint;
			pk->setName("table_a_pk");
			pk->setConstraintType(ConstraintType::PrimaryKey);
			pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
			table_a->addConstraint(pk);

			db_model->addTable(table_a);

			//Fill up the first scene so table_b lands in a freshly-opened second one
			for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
			{
				Table *filler = new Table;
				filler->setName(QString("filler_%1").arg(i));
				filler->setSchema(public_sch);
				db_model->addTable(filler);
			}

			Table *table_b = new Table;
			table_b->setName("table_b");
			table_b->setSchema(public_sch);
			db_model->addTable(table_b);

			Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
			db_model->addRelationship(rel);

			BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());
			QVERIFY(table_a_view->getRelMarkerItem() != nullptr);

			//Drags the relationship marker to a custom position, same as a real drag would via itemChange(ItemPositionHasChanged)
			QPointF custom_pos = table_a_view->getRelMarkerItem()->pos() + QPointF(40, -25);
			table_a_view->getRelMarkerItem()->setPos(custom_pos);
			saved_pos = table_a_view->getRelMarkerItem()->pos();

			model_wgt.saveModel(tmp_file);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_file);

			Table *table_a = dynamic_cast<Table *>(db_model->getObject("table_a", ObjectType::Table));
			QVERIFY(table_a != nullptr);

			BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());
			QVERIFY2(table_a_view->getRelMarkerItem() != nullptr, "table_a's relationship marker must survive reload");

			QPointF reloaded_pos = table_a_view->getRelMarkerItem()->pos();
			bool close_enough = std::abs(reloaded_pos.x() - saved_pos.x()) < 1.0 &&
													 std::abs(reloaded_pos.y() - saved_pos.y()) < 1.0;

			QVERIFY2(close_enough,
							 qPrintable(QString("saved (%1, %2) vs reloaded (%3, %4)")
													.arg(saved_pos.x()).arg(saved_pos.y())
													.arg(reloaded_pos.x()).arg(reloaded_pos.y())));
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Covers Fase 4.12: the three "Rearrange objects" algorithms restricted to a single scene
 * (SegByThreshold, where a schema doesn't map to a scene at all -- the trickiest of the three
 * segmentation modes for them, since rearrangeSchemasInGrid()/rearrangeTablesInSchemas() have no
 * SchemaView to work with there and fall back to a flat per-scene arrangement). Confirms none of
 * the three crash in that fallback, and that current_scene_only=true never touches the other
 * scene's tables -- including via a cross-scene relationship, which rearrangeTablesHierarchically()
 * must treat as not connected (its partner has no same-scene RelationshipView to traverse). */
void ModelWidgetTest::rearrangeAlgorithmsRespectSceneScopeInThresholdMode()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->setSegThreshold(3);
		db_model->createSystemObjects(true);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		QVERIFY(schema_pub != nullptr);

		std::vector<Table *> tables;

		for(unsigned i = 0; i < 5; i++)
		{
			Table *table = new Table;
			table->setName(QString("table_%1").arg(i));
			table->setSchema(schema_pub);

			Column *col = new Column;
			col->setName("id");
			col->setType(PgSqlType("serial"));
			table->addColumn(col);

			Constraint *pk = new Constraint;
			pk->setName(QString("table_%1_pk").arg(i));
			pk->setConstraintType(ConstraintType::PrimaryKey);
			pk->addColumn(table->getColumn("id"), Constraint::SourceCols);
			table->addConstraint(pk);

			db_model->addTable(table);
			tables.push_back(table);
		}

		//Threshold 3, 5 tables: table_0/1/2 land in the first scene, table_3/4 in the second
		QCOMPARE(model_wgt.getScenes().size(), 2);

		ObjectsScene *scene0 = model_wgt.getScenes().at(0);
		ObjectsScene *scene1 = model_wgt.getScenes().at(1);

		QCOMPARE(model_wgt.getSceneForObject(tables[0]), scene0);
		QCOMPARE(model_wgt.getSceneForObject(tables[3]), scene1);

		//Same-scene relationship, exercises the normal traversal
		Relationship *rel_same_scene = new Relationship(BaseRelationship::Relationship1n, tables[0], tables[1]);
		db_model->addRelationship(rel_same_scene);

		//Cross-scene (cut-off) relationship -- table_3 must never be reachable while scoped to scene0
		Relationship *rel_cross_scene = new Relationship(BaseRelationship::Relationship1n, tables[2], tables[3]);
		db_model->addRelationship(rel_cross_scene);

		QPointF table3_pos_before = dynamic_cast<BaseObjectView *>(tables[3]->getOverlyingObject())->pos();
		QPointF table4_pos_before = dynamic_cast<BaseObjectView *>(tables[4]->getOverlyingObject())->pos();

		model_wgt.setActiveScene(0);

		model_wgt.rearrangeTablesHierarchically(true);
		QCOMPARE(dynamic_cast<BaseObjectView *>(tables[3]->getOverlyingObject())->pos(), table3_pos_before);
		QCOMPARE(dynamic_cast<BaseObjectView *>(tables[4]->getOverlyingObject())->pos(), table4_pos_before);

		model_wgt.rearrangeSchemasInGrid(true);
		QCOMPARE(dynamic_cast<BaseObjectView *>(tables[3]->getOverlyingObject())->pos(), table3_pos_before);
		QCOMPARE(dynamic_cast<BaseObjectView *>(tables[4]->getOverlyingObject())->pos(), table4_pos_before);

		model_wgt.rearrangeTablesInSchemas(true);
		QCOMPARE(dynamic_cast<BaseObjectView *>(tables[3]->getOverlyingObject())->pos(), table3_pos_before);
		QCOMPARE(dynamic_cast<BaseObjectView *>(tables[4]->getOverlyingObject())->pos(), table4_pos_before);

		//"All scenes" mode: every scene is scoped internally, one at a time -- just needs to not crash
		model_wgt.rearrangeTablesInSchemas(false);
		model_wgt.rearrangeSchemasInGrid(false);
		model_wgt.rearrangeTablesHierarchically(false);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Covers the new cooperative cancellation support in DatabaseModel::loadModel(): the
 * is_canceled callback, checked once per object right after each s_objectLoaded tick, aborts the
 * load by throwing ErrorCode::OperationCancelled. Exercises the mechanism directly (a plain
 * callback, no TaskProgressWidget/GUI click involved -- that part isn't reachable from a test,
 * since ModelWidget::loadModel() keeps its TaskProgressWidget as a private local). Also covers the
 * pre-existing bug this change piggybacked a fix for: the outer catch in loadModel() used to leave
 * BaseGraphicObject's updates-enabled flag stuck at false on ANY load failure, not just a cancelled
 * one -- which would have broken rendering for every model loaded after this one, in this process */
void ModelWidgetTest::loadModelCanBeCancelledMidLoad()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_cancel_load.dbm");

	try
	{
		//Build and save a small model with a few tables to load back
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();
			db_model->createSystemObjects(true);

			Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
			QVERIFY(public_sch != nullptr);

			for(unsigned i = 0; i < 5; i++)
			{
				Table *table = new Table;
				table->setName(QString("table_%1").arg(i));
				table->setSchema(public_sch);

				Column *col = new Column;
				col->setName("id");
				col->setType(PgSqlType("serial"));
				table->addColumn(col);

				db_model->addTable(table);
			}

			model_wgt.saveModel(tmp_file);
		}

		//Reload it with a callback that requests cancellation on the very first object seen
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();
			db_model->createSystemObjects(false);

			QVERIFY2(BaseGraphicObject::isUpdatesEnabled(), "sanity: must start enabled, or the assertion below proves nothing");

			bool threw = false;
			ErrorCode caught_code = ErrorCode::Custom;

			try
			{
				db_model->loadModel(tmp_file, false, DatabaseModel::NoSegmentation, 0, false,
														 [](){ return true; });
			}
			catch(Exception &e)
			{
				threw = true;
				caught_code = e.getErrorCode();
			}

			QVERIFY2(threw, "cancelling mid-load must throw, not just stop silently");
			QCOMPARE(enum_t(caught_code), enum_t(ErrorCode::OperationCancelled));

			//Aborted on the first object -- the model must be left incomplete, not all 5 tables in it
			QVERIFY(db_model->getObjectList(ObjectType::Table)->size() < 5);

			QVERIFY2(BaseGraphicObject::isUpdatesEnabled(),
								"updates must be re-enabled even when the load was cancelled, not just on success");
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief Regression test for a real bug: show() used to re-derive cancel_btn's enabled state from
 * cancel_btn->isVisible(), but that call lands before QDialog::show() actually makes the dialog (and
 * so its children) visible -- isVisible() misreports false right at that point even though
 * setCancelable(true) had already been called, leaving the button visible but permanently
 * unclickable. Fixed by tracking the cancelable request in its own member instead of re-deriving it
 * from widget visibility. Covers both the fresh-show case and the reuse-after-a-click case. */
void ModelWidgetTest::taskProgressWidgetCancelButtonSurvivesShow()
{
	TaskProgressWidget task_prog_wgt;

	//Cancelable: button must end up both visible and enabled right after show(), not just visible
	task_prog_wgt.setCancelable(true);
	task_prog_wgt.show();

	QVERIFY2(task_prog_wgt.cancel_btn->isVisible(), "cancel_btn must be visible when cancelable");
	QVERIFY2(task_prog_wgt.cancel_btn->isEnabled(), "this is the bug: show() was disabling it right after setCancelable(true)");

	//Simulates a click (cancelTask() is a private slot -- QAbstractButton::click() triggers the same
	//press+release+clicked() sequence a real mouse click would, without needing to synthesize one)
	task_prog_wgt.cancel_btn->click();

	QVERIFY(task_prog_wgt.wasCanceled());
	QVERIFY2(!task_prog_wgt.cancel_btn->isEnabled(), "must disable itself on click, to not pile up further cancel requests");

	//Reused for a second task (same instance, same as how a caller might show() it again): show() must
	//reset both wasCanceled() and the button back to enabled, not leave it stuck disabled from the click above
	task_prog_wgt.show();

	QVERIFY2(!task_prog_wgt.wasCanceled(), "show() must reset the cancellation flag for the new task");
	QVERIFY2(task_prog_wgt.cancel_btn->isEnabled(), "show() must also re-enable the button, not just hide the staleness");

	task_prog_wgt.close();

	//Not cancelable: button must stay hidden through show(), regardless of the above
	TaskProgressWidget task_prog_wgt2;
	task_prog_wgt2.show();

	QVERIFY2(!task_prog_wgt2.cancel_btn->isVisible(), "cancel_btn must stay hidden when setCancelable() was never called");

	task_prog_wgt2.close();
}

void ModelWidgetTest::doubleClickingARelMarkerEmitsItsTable()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		Table *table_a = new Table, *table_b = new Table;

		table_a->setName("table_a");
		table_a->setSchema(public_sch);

		Column *col = new Column;
		col->setName("id");
		col->setType(PgSqlType("serial"));
		table_a->addColumn(col);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);
		db_model->addTable(table_a);

		for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
		{
			Table *filler = new Table;
			filler->setName(QString("filler_%1").arg(i));
			filler->setSchema(public_sch);
			db_model->addTable(filler);
		}

		table_b->setName("table_b");
		table_b->setSchema(public_sch);
		db_model->addTable(table_b);
		db_model->addRelationship(new Relationship(BaseRelationship::Relationship1n, table_a, table_b));

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());
		QVERIFY(table_a_view->getRelMarkerItem() != nullptr);

		//The marker's label (so its hit area) is refreshed once control returns to the event loop
		QCoreApplication::processEvents();

		ObjectsScene *scn = model_wgt.getSceneForObject(table_a);
		QSignalSpy table_spy(scn, &ObjectsScene::s_relMarkerDoubleClicked),
							 obj_spy(scn, &ObjectsScene::s_objectDoubleClicked);

		table_a_view->getRelMarkerItem()->setSelected(true);

		QGraphicsSceneMouseEvent event(QEvent::GraphicsSceneMouseDoubleClick);
		event.setButton(Qt::LeftButton);
		event.setButtons(Qt::LeftButton);

		/* The marker's overall rect center can fall in a gap between its line and its label, so
		 * the click lands on the center of the first child that actually resolves back to the marker */
		RelMarkerItem *rel_marker = table_a_view->getRelMarkerItem();
		QPointF click_pos;

		for(auto &child : rel_marker->childItems())
		{
			QPointF pos = child->sceneBoundingRect().center();

			QGraphicsItem *hit = scn->itemAt(pos, QTransform());

			if(hit && (hit == rel_marker || hit->group() == rel_marker))
			{
				click_pos = pos;
				break;
			}
		}

		QVERIFY(!click_pos.isNull());
		event.setScenePos(click_pos);

		//The signal opens the (modal) relationships form, so it's closed from outside to let the event return
		bool form_shown = false;
		QTimer::singleShot(200, [&form_shown](){
			BaseForm *form = qobject_cast<BaseForm *>(QApplication::activeModalWidget());
			form_shown = (form != nullptr);

			if(form)
				form->accept();
		});

		QCoreApplication::sendEvent(scn, &event);

		QVERIFY2(form_shown, "double-clicking a relationship marker must open the cross-scene relationships form");
		QCOMPARE(table_spy.count(), 1);
		QCOMPARE(table_spy.at(0).at(0).value<BaseTable *>(), table_a);
		QCOMPARE(obj_spy.count(), 0);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void ModelWidgetTest::tableRelsWidgetListsAndRefreshesRelationships()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		Table *table_a = new Table, *table_b = new Table;

		table_a->setName("table_a");
		table_a->setSchema(public_sch);

		Column *col = new Column;
		col->setName("id");
		col->setType(PgSqlType("serial"));
		table_a->addColumn(col);

		Constraint *pk = new Constraint;
		pk->setName("table_a_pk");
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
		table_a->addConstraint(pk);
		db_model->addTable(table_a);

		for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
		{
			Table *filler = new Table;
			filler->setName(QString("filler_%1").arg(i));
			filler->setSchema(public_sch);
			db_model->addTable(filler);
		}

		table_b->setName("table_b");
		table_b->setSchema(public_sch);
		db_model->addTable(table_b);

		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
		db_model->addRelationship(rel);

		TableRelsWidget table_rels_wgt;
		table_rels_wgt.setAttributes(db_model, table_a);

		CustomTableWidget *rels_tab = table_rels_wgt.findChild<CustomTableWidget *>("cross_rels_tab");
		ObjectSelectorWidget *table_sel = table_rels_wgt.findChild<ObjectSelectorWidget *>();

		QVERIFY(table_sel != nullptr);
		QCOMPARE(table_sel->getSelectedObject(), table_a);
		QVERIFY(!table_rels_wgt.windowTitle().isEmpty());
		QVERIFY(rels_tab != nullptr);
		QCOMPARE(rels_tab->getRowCount(), 1u);
		QCOMPARE(rels_tab->getCellText(0, 0), rel->getName());
		QCOMPARE(rels_tab->getCellText(0, 2), table_b->getSignature(true));

		//Double-clicking a row asks for that relationship's edition
		QSignalSpy rel_spy(&table_rels_wgt, &TableRelsWidget::s_objectActivated);
		emit rels_tab->s_cellDoubleClicked(0, 0);
		QCOMPARE(rel_spy.count(), 1);
		QCOMPARE(rel_spy.at(0).at(0).value<BaseObject *>(), rel);

		//Once the relationship is gone, refreshing drops it from the grid
		db_model->removeRelationship(rel);
		table_rels_wgt.updateRelationships();
		QCOMPARE(rels_tab->getRowCount(), 0u);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Builds a model where table_a and table_b live in different scenes (threshold mode)
and are linked by rel, so table_a's relationship marker lists rel */
static void buildCrossSceneModel(ModelWidget &model_wgt, Table *&table_a, Table *&table_b, Relationship *&rel)
{
	DatabaseModel *db_model = model_wgt.getDatabaseModel();

	db_model->setSegmentationMode(DatabaseModel::SegByThreshold);
	db_model->createSystemObjects(true);

	Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
	table_a = new Table;
	table_b = new Table;

	table_a->setName("table_a");
	table_a->setSchema(public_sch);

	Column *col = new Column;
	col->setName("id");
	col->setType(PgSqlType("serial"));
	table_a->addColumn(col);

	Constraint *pk = new Constraint;
	pk->setName("table_a_pk");
	pk->setConstraintType(ConstraintType::PrimaryKey);
	pk->addColumn(table_a->getColumn("id"), Constraint::SourceCols);
	table_a->addConstraint(pk);
	db_model->addTable(table_a);

	for(unsigned i = 0; i < db_model->getSegThreshold(); i++)
	{
		Table *filler = new Table;
		filler->setName(QString("filler_%1").arg(i));
		filler->setSchema(public_sch);
		db_model->addTable(filler);
	}

	table_b->setName("table_b");
	table_b->setSchema(public_sch);
	db_model->addTable(table_b);

	rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
	db_model->addRelationship(rel);
}

void ModelWidgetTest::crossSceneRelsWidgetIgnoresStaleRelationship()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		Table *table_a = nullptr, *table_b = nullptr;
		Relationship *rel = nullptr;

		buildCrossSceneModel(model_wgt, table_a, table_b, rel);

		TableRelsWidget cross_wgt;
		cross_wgt.setAttributes(db_model, table_a);

		CustomTableWidget *rels_tab = cross_wgt.findChild<CustomTableWidget *>("cross_rels_tab");
		QCOMPARE(rels_tab->getRowCount(), 1u);

		//The relationship is removed behind the grid's back, so its row is now stale
		db_model->removeRelationship(rel);
		delete rel;

		QSignalSpy rel_spy(&cross_wgt, &TableRelsWidget::s_objectActivated);
		emit rels_tab->s_cellDoubleClicked(0, 0);

		QCOMPARE(rel_spy.count(), 0);
		QCOMPARE(rels_tab->getRowCount(), 0u);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void ModelWidgetTest::crossSceneRelsWidgetSurvivesItsTableBeingRemoved()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		Table *table_a = nullptr, *table_b = nullptr;
		Relationship *rel = nullptr;

		buildCrossSceneModel(model_wgt, table_a, table_b, rel);

		TableRelsWidget cross_wgt;
		cross_wgt.setAttributes(db_model, table_a);

		CustomTableWidget *rels_tab = cross_wgt.findChild<CustomTableWidget *>("cross_rels_tab");
		ObjectSelectorWidget *table_sel = cross_wgt.findChild<ObjectSelectorWidget *>();
		QCOMPARE(rels_tab->getRowCount(), 1u);

		//Both the relationship and the widget's own table are deleted, as a cascade removal would do
		db_model->removeRelationship(rel);
		delete rel;
		db_model->removeTable(table_a);
		delete table_a;

		cross_wgt.updateRelationships();

		QCOMPARE(rels_tab->getRowCount(), 0u);
		QVERIFY(table_sel->getSelectedObject() == nullptr);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void ModelWidgetTest::closingModelWidgetDestroysItsDatabaseModel()
{
	try
	{
		ModelWidget *model_wgt = new ModelWidget;
		DatabaseModel *db_model = model_wgt->getDatabaseModel();
		bool destroyed = false;

		connect(db_model, &QObject::destroyed, this, [&destroyed](){ destroyed = true; });
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		Table *table = new Table, *removed_table = new Table;

		table->setName("tab");
		table->setSchema(public_sch);
		db_model->addTable(table);

		/* A table taken out of the model but still alive (as the operation list's pool keeps it)
		 * must not stop the model from being destroyed */
		removed_table->setName("removed_tab");
		removed_table->setSchema(public_sch);
		db_model->addTable(removed_table);
		db_model->removeTable(removed_table);

		delete model_wgt;
		delete removed_table;

		QVERIFY2(destroyed, "deleting the model widget must destroy the database model it owns");
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Makes ModelWidget::pasteObjects() ask the user for a new name (through the
ObjectRenameWidget dialog) for each pasted/duplicated object, which is what happens by default.
In duplicate mode this is also what makes the pasted children refer to the new table. */
static void askForNewNamesOnPaste()
{
	GeneralConfigWidget::appendConfigurationSection(Attributes::Configuration,
																									 {{ Attributes::UseDefDisambiguation, Attributes::False }});
}

/*! \brief Makes ModelWidget::pasteObjects() use the default disambiguation convention for
duplicated names (the "Ignore" option of the ObjectRenameWidget dialog) instead of asking the
user for a new name. No dialog is shown in this mode. */
static void useDefaultNameDisambiguation()
{
	GeneralConfigWidget::appendConfigurationSection(Attributes::Configuration,
																									 {{ Attributes::UseDefDisambiguation, Attributes::True }});
}

/*! \brief Plays the user on the modal dialogs shown while objects are pasted: appends "_dup" to
the name proposed by the ObjectRenameWidget and applies it, accepting any other dialog as is. */
static void startAnsweringPasteDialogs(QTimer &poll_timer)
{
	poll_timer.setInterval(20);

	QObject::connect(&poll_timer, &QTimer::timeout, [](){
		QDialog *dlg = qobject_cast<QDialog *>(qApp->activeModalWidget());
		ObjectRenameWidget *rename_wgt = qobject_cast<ObjectRenameWidget *>(dlg);

		if(rename_wgt)
		{
			rename_wgt->new_name_edt->setText(rename_wgt->new_name_edt->text() + "_dup");
			rename_wgt->apply_btn->click();
		}
		else if(dlg)
			dlg->accept();
	});

	poll_timer.start();
}

/*! \brief Builds, in the database model of model_wgt, a table that has a primary key, a
foreign key (to a second table), an index and a trigger, i.e., every kind of table object that
DatabaseModel::createXXX() inserts in the parent table on its own. Returns the table with the
children and its referenced table through the out parameter. */
static Table *createTableWithAllChildren(DatabaseModel *db_model, const QString &name, Table *&ref_table)
{
	Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));

	ref_table = new Table;
	ref_table->setName(name + "_ref");
	ref_table->setSchema(schema_pub);

	Column *col = new Column;
	col->setName("id");
	col->setType(PgSqlType("serial"));
	ref_table->addColumn(col);

	Constraint *constr = new Constraint;
	constr->setName(name + "_ref_pk");
	constr->setConstraintType(ConstraintType::PrimaryKey);
	constr->addColumn(ref_table->getColumn("id"), Constraint::SourceCols);
	ref_table->addConstraint(constr);

	Table *table = new Table;
	table->setName(name);
	table->setSchema(schema_pub);

	col = new Column;
	col->setName("id");
	col->setType(PgSqlType("serial"));
	table->addColumn(col);

	col = new Column;
	col->setName("ref_id");
	col->setType(PgSqlType("integer"));
	table->addColumn(col);

	constr = new Constraint;
	constr->setName(name + "_pk");
	constr->setConstraintType(ConstraintType::PrimaryKey);
	constr->addColumn(table->getColumn("id"), Constraint::SourceCols);
	table->addConstraint(constr);

	constr = new Constraint;
	constr->setName(name + "_fk");
	constr->setConstraintType(ConstraintType::ForeignKey);
	constr->addColumn(table->getColumn("ref_id"), Constraint::SourceCols);
	constr->addColumn(ref_table->getColumn("id"), Constraint::ReferencedCols);
	constr->setReferencedTable(ref_table);
	table->addConstraint(constr);

	Index *idx = new Index;
	idx->setName(name + "_idx");
	idx->addIndexElement(table->getColumn("ref_id"), nullptr, nullptr, false, true, false);
	table->addObject(idx);

	Function *func = db_model->getObject(name + "_trg_func()", ObjectType::Function) ?
									 dynamic_cast<Function *>(db_model->getObject(name + "_trg_func()", ObjectType::Function)) : nullptr;

	if(!func)
	{
		func = new Function;
		func->setName(name + "_trg_func");
		func->setSchema(schema_pub);
		func->setLanguage(db_model->getObject(DefaultLanguages::PlPgsql, ObjectType::Language));
		func->setReturnType(PgSqlType("trigger"));
		func->setFunctionSource("BEGIN RETURN NEW; END;");
		db_model->addFunction(func);
	}

	Trigger *trigger = new Trigger;
	trigger->setName(name + "_trg");
	trigger->setFunction(func);
	trigger->setEvent(EventType::OnInsert, true);
	trigger->setExecutePerRow(true);
	table->addObject(trigger);

	db_model->addTable(ref_table);
	db_model->addTable(table);

	return table;
}

/*! \brief The table objects pasted from XML (constraints, triggers, indexes, rules, and
policies) are already inserted in the parent table by DatabaseModel::createXXX(). ModelWidget::
pasteObjects() used to delete them anyway (heap-use-after-free: the table kept dangling
pointers, which setCodeInvalidated() read as soon as another object was added to the table).
Duplicating a table is the real-world scenario that triggers it; this test fails under ASAN
if the bug comes back. */
void ModelWidgetTest::duplicatingATableKeepsItsPastedChildrenOwnedByTheNewTable()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		Table *ref_table = nullptr;

		askForNewNamesOnPaste();
		db_model->createSystemObjects(true);
		Table *table = createTableWithAllChildren(db_model, "table_a", ref_table);

		QCOMPARE(db_model->getObjectList(ObjectType::Table)->size(), static_cast<size_t>(2));

		//Auto-accepts the dialogs shown while the table is being duplicated (e.g. object renaming)
		QTimer poll_timer;

		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(table)));

		startAnsweringPasteDialogs(poll_timer);
		QMetaObject::invokeMethod(&model_wgt, "duplicateObject", Qt::DirectConnection);
		poll_timer.stop();

		QCOMPARE(db_model->getObjectList(ObjectType::Table)->size(), static_cast<size_t>(3));

		Table *dup_table = nullptr;

		for(auto &obj : *db_model->getObjectList(ObjectType::Table))
		{
			if(obj != table && obj != ref_table)
				dup_table = dynamic_cast<Table *>(obj);
		}

		QVERIFY2(dup_table != nullptr, "the duplicated table must exist in the model");

		//The names typed by the user are used as they are (no suffix is appended to them)
		QCOMPARE(dup_table->getName(), QString("table_a_dup"));
		QVERIFY(dup_table->getObject("table_a_trg_dup", ObjectType::Trigger) != nullptr);
		QVERIFY(dup_table->getObject("table_a_idx_dup", ObjectType::Index) != nullptr);

		for(auto type : { ObjectType::Constraint, ObjectType::Trigger, ObjectType::Index })
		{
			for(auto &tab_obj : *dup_table->getObjectList(type))
			{
				QVERIFY2(tab_obj->getParentTable() == dup_table,
								 qPrintable(QString("%1 `%2' must belong to the duplicated table").arg(tab_obj->getTypeName(), tab_obj->getName())));

				//Strict search: pointer identity, not names
				QVERIFY2(dup_table->getObjectIndex(tab_obj, true) >= 0,
								 qPrintable(QString("%1 `%2' must be reachable through the duplicated table").arg(tab_obj->getTypeName(), tab_obj->getName())));
			}
		}

		//PK (from the table's own XML) + FK
		QCOMPARE(dup_table->getObjectList(ObjectType::Constraint)->size(), static_cast<size_t>(2));
		QCOMPARE(dup_table->getObjectList(ObjectType::Trigger)->size(), static_cast<size_t>(1));
		QCOMPARE(dup_table->getObjectList(ObjectType::Index)->size(), static_cast<size_t>(1));

		/* Walks over every child of the duplicated table. With the bug, this read the freed
		 * trigger/index/foreign key (ASAN heap-use-after-free) */
		dup_table->setCodeInvalidated(true);
		dup_table->getSourceCode(SchemaParser::SqlCode);
		dup_table->getSourceCode(SchemaParser::XmlCode);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief The objects created from the pasted XML must also be registered on the operation
list (so the paste can be undone). Before the fix they were deleted instead, so no operation
was registered for the triggers, indexes and foreign keys. */
void ModelWidgetTest::duplicatingATableRegistersItsPastedChildrenOnTheOperationList()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		OperationList *op_list = model_wgt.getOperationList();
		Table *ref_table = nullptr;

		askForNewNamesOnPaste();
		db_model->createSystemObjects(true);
		Table *table = createTableWithAllChildren(db_model, "table_a", ref_table);

		op_list->removeOperations();

		QTimer poll_timer;

		QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
															 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(table)));

		startAnsweringPasteDialogs(poll_timer);
		QMetaObject::invokeMethod(&model_wgt, "duplicateObject", Qt::DirectConnection);
		poll_timer.stop();

		/* The table itself plus its trigger, index, and foreign key (the primary key
		 * is created along with the table) */
		QVERIFY2(op_list->getCurrentSize() >= 4,
						 qPrintable(QString("expected at least 4 registered operations but got %1").arg(op_list->getCurrentSize())));

		QVERIFY(op_list->isUndoAvailable());
		op_list->undoOperation();

		QCOMPARE(db_model->getObjectList(ObjectType::Table)->size(), static_cast<size_t>(2));
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Copying table objects and pasting them over another table follows the same code path
(createXXX() inserts the pasted object in the receiver table) and used to leave the receiver with
dangling pointers too. */
void ModelWidgetTest::pastingTableChildrenOntoAnotherTableKeepsThem()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		Table *ref_table = nullptr;

		askForNewNamesOnPaste();
		db_model->createSystemObjects(true);
		Table *src_table = createTableWithAllChildren(db_model, "table_src", ref_table);

		Schema *schema_pub = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		Table *dst_table = new Table;
		dst_table->setName("table_dst");
		dst_table->setSchema(schema_pub);

		for(auto &col_name : { "id", "ref_id" })
		{
			Column *col = new Column;
			col->setName(col_name);
			col->setType(PgSqlType(QString(col_name) == "id" ? "serial" : "integer"));
			dst_table->addColumn(col);
		}

		db_model->addTable(dst_table);

		QTimer poll_timer;

		startAnsweringPasteDialogs(poll_timer);

		for(auto type : { ObjectType::Trigger, ObjectType::Index })
		{
			BaseObject *tab_obj = src_table->getObjectList(type)->front();

			QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
																 Q_ARG(BaseObject *, tab_obj));
			QMetaObject::invokeMethod(&model_wgt, "copyObjects", Qt::DirectConnection,
																 Q_ARG(bool, false), Q_ARG(bool, false));

			QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
																 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(dst_table)));
			QMetaObject::invokeMethod(&model_wgt, "pasteObjects", Qt::DirectConnection, Q_ARG(bool, false));
		}

		poll_timer.stop();

		QCOMPARE(dst_table->getObjectList(ObjectType::Trigger)->size(), static_cast<size_t>(1));
		QCOMPARE(dst_table->getObjectList(ObjectType::Index)->size(), static_cast<size_t>(1));

		for(auto type : { ObjectType::Trigger, ObjectType::Index })
		{
			TableObject *pasted = dst_table->getObjectList(type)->front();

			QVERIFY(pasted->getParentTable() == dst_table);
			QVERIFY(dst_table->getObjectIndex(pasted, true) >= 0);
		}

		//Reads every child of the receiver table (ASAN reports it if any of them was freed)
		dst_table->setCodeInvalidated(true);
		dst_table->getSourceCode(SchemaParser::SqlCode);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Selects the table in model_wgt and duplicates it through the real "Duplicate" action
code path, returning the table that was added to the model (nullptr if there is none). */
static Table *duplicateTable(ModelWidget &model_wgt, Table *table)
{
	DatabaseModel *db_model = model_wgt.getDatabaseModel();
	std::vector<BaseObject *> prev_tables = *db_model->getObjectList(ObjectType::Table);
	Table *dup_table = nullptr;

	QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
														 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(table)));
	QMetaObject::invokeMethod(&model_wgt, "duplicateObject", Qt::DirectConnection);

	for(auto &obj : *db_model->getObjectList(ObjectType::Table))
	{
		if(std::find(prev_tables.begin(), prev_tables.end(), obj) == prev_tables.end())
			dup_table = dynamic_cast<Table *>(obj);
	}

	return dup_table;
}

/*! \brief Checks that the table has exactly the objects createTableWithAllChildren() creates
(PK + FK, one index, and one trigger), all of them owned by it. */
static void verifyTableHasAllChildren(Table *tab)
{
	QCOMPARE(tab->getObjectList(ObjectType::Constraint)->size(), static_cast<size_t>(2));
	QCOMPARE(tab->getObjectList(ObjectType::Trigger)->size(), static_cast<size_t>(1));
	QCOMPARE(tab->getObjectList(ObjectType::Index)->size(), static_cast<size_t>(1));

	for(auto type : { ObjectType::Constraint, ObjectType::Trigger, ObjectType::Index })
	{
		for(auto &tab_obj : *tab->getObjectList(type))
		{
			QVERIFY2(tab_obj->getParentTable() == tab && tab->getObjectIndex(tab_obj, true) >= 0,
							 qPrintable(QString("%1 `%2' must be owned by table `%3'").arg(tab_obj->getTypeName(), tab_obj->getName(), tab->getName())));
		}
	}
}

/*! \brief With the default name disambiguation (no dialog, i.e., the user doesn't type new names)
the duplicated table must be just as complete as with the manual one. It used to come out with only
columns and primary key: the XML of the children referred to the original table's name, because the
duplicate was only renamed after being created, so they were silently rejected as duplicates of the
original table's own objects. */
void ModelWidgetTest::duplicatingATableWithDefaultNameDisambiguationCopiesAllItsChildren()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		Table *ref_table = nullptr;

		useDefaultNameDisambiguation();
		db_model->createSystemObjects(true);
		Table *table = createTableWithAllChildren(db_model, "table_a", ref_table);

		QTimer poll_timer;
		startAnsweringPasteDialogs(poll_timer);
		Table *dup_table = duplicateTable(model_wgt, table);
		poll_timer.stop();

		QVERIFY2(dup_table != nullptr, "the duplicated table must exist in the model");
		QCOMPARE(dup_table->getName(), QString("table_a_cp"));
		QCOMPARE(table->getName(), QString("table_a"));

		//The original is untouched and the duplicate is complete
		verifyTableHasAllChildren(table);
		verifyTableHasAllChildren(dup_table);

		QVERIFY(dup_table->getObject("table_a_pk", ObjectType::Constraint) != nullptr);
		QVERIFY(dup_table->getObject("table_a_fk", ObjectType::Constraint) != nullptr);
		QVERIFY(dup_table->getObject("table_a_idx", ObjectType::Index) != nullptr);
		QVERIFY(dup_table->getObject("table_a_trg", ObjectType::Trigger) != nullptr);

		dup_table->setCodeInvalidated(true);
		dup_table->getSourceCode(SchemaParser::SqlCode);
		dup_table->getSourceCode(SchemaParser::XmlCode);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Each duplication must get its own unique name and own its children; the second
one must not stack its children on the first duplicate or on the original. */
void ModelWidgetTest::duplicatingTheSameTableTwiceWithDefaultNameDisambiguation()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		Table *ref_table = nullptr;

		useDefaultNameDisambiguation();
		db_model->createSystemObjects(true);
		Table *table = createTableWithAllChildren(db_model, "table_a", ref_table);

		QTimer poll_timer;
		startAnsweringPasteDialogs(poll_timer);
		Table *dup_1 = duplicateTable(model_wgt, table);
		Table *dup_2 = duplicateTable(model_wgt, table);
		poll_timer.stop();

		QVERIFY(dup_1 != nullptr && dup_2 != nullptr);
		QVERIFY(dup_1 != dup_2);
		QVERIFY2(dup_1->getName() != dup_2->getName(), "each duplicate must have its own name");

		verifyTableHasAllChildren(table);
		verifyTableHasAllChildren(dup_1);
		verifyTableHasAllChildren(dup_2);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Objects without children (a schema here) must keep getting their own unique name when
duplicated, with the default disambiguation as well as with the manual one. */
void ModelWidgetTest::duplicatingNonTableObjectsStillGetsAUniqueName()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->createSystemObjects(true);

		Schema *schema = new Schema;
		schema->setName("schema_x");
		db_model->addSchema(schema);

		QTimer poll_timer;

		for(bool use_defaults : { true, false })
		{
			if(use_defaults)
				useDefaultNameDisambiguation();
			else
				askForNewNamesOnPaste();

			startAnsweringPasteDialogs(poll_timer);

			QMetaObject::invokeMethod(&model_wgt, "configurePopupMenu", Qt::DirectConnection,
																 Q_ARG(BaseObject *, dynamic_cast<BaseObject *>(schema)));
			QMetaObject::invokeMethod(&model_wgt, "duplicateObject", Qt::DirectConnection);
			poll_timer.stop();
			poll_timer.disconnect();
		}

		//schema_x_cp (default) and schema_x_dup (typed name, in manual mode); the original is kept
		QVERIFY(db_model->getObject("schema_x", ObjectType::Schema) == schema);
		QVERIFY(db_model->getObject("schema_x_cp", ObjectType::Schema) != nullptr);
		QVERIFY(db_model->getObject("schema_x_dup", ObjectType::Schema) != nullptr);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Creates a table with an "id" primary key named name in schema, so it can be the "1" side of a relationship */
static Table *createTableWithPk(DatabaseModel *db_model, const QString &name, Schema *schema)
{
	Table *table = new Table;

	table->setName(name);
	table->setSchema(schema);

	Column *col = new Column;
	col->setName("id");
	col->setType(PgSqlType("serial"));
	table->addColumn(col);

	Constraint *pk = new Constraint;
	pk->setName(name + "_pk");
	pk->setConstraintType(ConstraintType::PrimaryKey);
	pk->addColumn(table->getColumn("id"), Constraint::SourceCols);
	table->addConstraint(pk);

	db_model->addTable(table);
	return table;
}

/*! \brief With the hide relationships option on, a relationship between tables of the same scene gets no
RelationshipView: it's listed (as hidden) by the relationship marker of both tables. Removing it clears them */
void ModelWidgetTest::hiddenRelationshipsAreRoutedToTheRelMarker()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setHideRelationships(true);
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		Table *table_a = createTableWithPk(db_model, "table_a", public_sch),
					*table_b = createTableWithPk(db_model, "table_b", public_sch);
		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject()),
									*table_b_view = dynamic_cast<BaseTableView *>(table_b->getOverlyingObject());

		//A table without relationships has no marker at all
		QVERIFY(table_a_view->getRelMarkerItem() == nullptr);

		db_model->addRelationship(rel);

		QVERIFY2(rel->getOverlyingObject() == nullptr, "a hidden relationship must not get a RelationshipView");

		for(auto &view : { table_a_view, table_b_view })
		{
			QCOMPARE(view->getHiddenRelsCount(), 1);
			QCOMPARE(view->getExternalRelsCount(), 0);
			QVERIFY(view->getRelMarkerItem() != nullptr);
			QCOMPARE(view->getRelMarkerItem()->getHiddenRelsCount(), 1);
			QCOMPARE(view->getRelMarkerItem()->getCrossRelsCount(), 0);
		}

		db_model->removeRelationship(rel);

		for(auto &view : { table_a_view, table_b_view })
		{
			QCOMPARE(view->getHiddenRelsCount(), 0);
			QVERIFY(view->getRelMarkerItem() == nullptr);
		}
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief A self-relationship is routed once per side, both landing on the same table view: it must be
registered, and counted, only once */
void ModelWidgetTest::selfRelationshipIsHiddenOnlyOnce()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setHideRelationships(true);
		db_model->createSystemObjects(true);

		Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		Table *table_a = createTableWithPk(db_model, "table_a", public_sch);
		Relationship *rel = new Relationship(BaseRelationship::Relationship1n, table_a, table_a);

		db_model->addRelationship(rel);

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());

		QVERIFY(rel->getOverlyingObject() == nullptr);
		QCOMPARE(table_a_view->getHiddenRelsCount(), 1);
		QVERIFY(table_a_view->getRelMarkerItem() != nullptr);
		QCOMPARE(table_a_view->getRelMarkerItem()->getHiddenRelsCount(), 1);

		db_model->removeRelationship(rel);
		QVERIFY(table_a_view->getRelMarkerItem() == nullptr);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief Builds a schema-segmented model with the hide relationships option on: table_a and table_c live
in schema_a, table_b in schema_b. The relationship a-c is hidden, a-b is cross-scene */
static void buildHiddenAndCrossModel(ModelWidget &model_wgt, Table *&table_a, Table *&table_b, Table *&table_c,
																		 Relationship *&rel_ac, Relationship *&rel_ab)
{
	DatabaseModel *db_model = model_wgt.getDatabaseModel();

	db_model->setSegmentationMode(DatabaseModel::SegBySchema);
	db_model->setHideRelationships(true);
	db_model->createSystemObjects(true);

	Schema *schema_a = new Schema, *schema_b = new Schema;

	schema_a->setName("schema_a");
	schema_b->setName("schema_b");
	db_model->addSchema(schema_a);
	db_model->addSchema(schema_b);

	table_a = createTableWithPk(db_model, "table_a", schema_a);
	table_b = createTableWithPk(db_model, "table_b", schema_b);
	table_c = createTableWithPk(db_model, "table_c", schema_a);

	rel_ac = new Relationship(BaseRelationship::Relationship1n, table_a, table_c);
	db_model->addRelationship(rel_ac);

	rel_ab = new Relationship(BaseRelationship::Relationship1n, table_a, table_b);
	db_model->addRelationship(rel_ab);
}

void ModelWidgetTest::hiddenAndCrossSceneRelationshipsAreCountedSeparately()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		Table *table_a = nullptr, *table_b = nullptr, *table_c = nullptr;
		Relationship *rel_ac = nullptr, *rel_ab = nullptr;

		buildHiddenAndCrossModel(model_wgt, table_a, table_b, table_c, rel_ac, rel_ab);

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject()),
									*table_b_view = dynamic_cast<BaseTableView *>(table_b->getOverlyingObject()),
									*table_c_view = dynamic_cast<BaseTableView *>(table_c->getOverlyingObject());

		QVERIFY(rel_ac->getOverlyingObject() == nullptr);
		QVERIFY(rel_ab->getOverlyingObject() == nullptr);

		QCOMPARE(table_a_view->getHiddenRelationships(), QList<BaseRelationship *>({ rel_ac }));
		QCOMPARE(table_a_view->getExternalRelationships(), QList<BaseRelationship *>({ rel_ab }));
		QCOMPARE(table_a_view->getRelMarkerItem()->getHiddenRelsCount(), 1);
		QCOMPARE(table_a_view->getRelMarkerItem()->getCrossRelsCount(), 1);

		//The marker label is refreshed once control returns to the event loop
		QCoreApplication::processEvents();
		QVERIFY(table_a_view->getRelMarkerItem()->boundingRect().height() > 0);

		QCOMPARE(table_c_view->getHiddenRelsCount(), 1);
		QCOMPARE(table_c_view->getExternalRelsCount(), 0);
		QCOMPARE(table_b_view->getHiddenRelsCount(), 0);
		QCOMPARE(table_b_view->getExternalRelsCount(), 1);

		//Removing a hidden relationship leaves the cross-scene one alone
		db_model->removeRelationship(rel_ac);
		QCOMPARE(table_a_view->getRelMarkerItem()->getHiddenRelsCount(), 0);
		QCOMPARE(table_a_view->getRelMarkerItem()->getCrossRelsCount(), 1);
		QVERIFY(table_c_view->getRelMarkerItem() == nullptr);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void ModelWidgetTest::relocatingATableReclassifiesItsHiddenRelationships()
{
	try
	{
		ModelWidget model_wgt;
		Table *table_a = nullptr, *table_b = nullptr, *table_c = nullptr;
		Relationship *rel_ac = nullptr, *rel_ab = nullptr;

		buildHiddenAndCrossModel(model_wgt, table_a, table_b, table_c, rel_ac, rel_ab);

		//table_b joins its partners' scene: a-b stops being cross-scene and becomes hidden too
		model_wgt.relocateObjectView(table_b, model_wgt.getSceneForObject(table_a));

		BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject()),
									*table_b_view = dynamic_cast<BaseTableView *>(table_b->getOverlyingObject());

		QVERIFY(rel_ab->getOverlyingObject() == nullptr);
		QCOMPARE(table_a_view->getHiddenRelsCount(), 2);
		QCOMPARE(table_a_view->getExternalRelsCount(), 0);
		QCOMPARE(table_b_view->getHiddenRelsCount(), 1);
		QCOMPARE(table_b_view->getExternalRelsCount(), 0);
		QVERIFY(table_b_view->getRelMarkerItem() != nullptr);

		//table_c leaves: a-c turns cross-scene, a-b stays hidden
		model_wgt.relocateObjectView(table_c, model_wgt.getSchemaScene(dynamic_cast<Schema *>(model_wgt.getDatabaseModel()->getObject("schema_b", ObjectType::Schema))));

		table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());

		QCOMPARE(table_a_view->getHiddenRelationships(), QList<BaseRelationship *>({ rel_ab }));
		QCOMPARE(table_a_view->getExternalRelationships(), QList<BaseRelationship *>({ rel_ac }));
		QCOMPARE(table_a_view->getRelMarkerItem()->getHiddenRelsCount(), 1);
		QCOMPARE(table_a_view->getRelMarkerItem()->getCrossRelsCount(), 1);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief The option is written to the file only when enabled, taking effect on the next load, and the
active value (hide_rels) only follows the saved one after the reload */
void ModelWidgetTest::hideRelationshipsOptionSurvivesSaveAndReload()
{
	const auto alert = GeneralConfigWidget::getConfigurationParam(Attributes::Configuration, Attributes::AlertSaveReloadModel);
	GeneralConfigWidget::appendConfigurationSection(Attributes::Configuration, {{Attributes::AlertSaveReloadModel, Attributes::False}});
	const auto restore_alert = qScopeGuard([&] {
		GeneralConfigWidget::appendConfigurationSection(Attributes::Configuration, {{Attributes::AlertSaveReloadModel, alert}});
	});
	QString tmp_on = QDir::temp().absoluteFilePath("modelwidgettest_hide_rels_on.dbm"),
					tmp_off = QDir::temp().absoluteFilePath("modelwidgettest_hide_rels_off.dbm");

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(true);

			Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
			Table *table_a = createTableWithPk(db_model, "table_a", public_sch),
						*table_b = createTableWithPk(db_model, "table_b", public_sch);

			db_model->addRelationship(new Relationship(BaseRelationship::Relationship1n, table_a, table_b));

			//Pending change: the current session still draws the relationship
			model_wgt.setPendingHideRelationships(true);
			QVERIFY(!db_model->isHideRelationships());
			QVERIFY(db_model->isSavedHideRelationships());
			QVERIFY(dynamic_cast<BaseTableView *>(table_a->getOverlyingObject())->getRelMarkerItem() == nullptr);

			model_wgt.saveModel(tmp_on);

			model_wgt.setPendingHideRelationships(false);
			model_wgt.saveModel(tmp_off);
		}

		QVERIFY(!UtilsNs::loadFile(tmp_off).contains("hide-rels"));
		QVERIFY(UtilsNs::loadFile(tmp_on).contains("hide-rels=\"true\""));

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_on);

			QVERIFY(db_model->isHideRelationships());
			QVERIFY(db_model->isSavedHideRelationships());

			Table *table_a = dynamic_cast<Table *>(db_model->getObject("table_a", ObjectType::Table));
			BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());

			QCOMPARE(table_a_view->getHiddenRelsCount(), 1);
			QVERIFY(table_a_view->getHiddenRelationships().first()->getOverlyingObject() == nullptr);
		}

		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(false);
			model_wgt.loadModel(tmp_off);

			QVERIFY(!db_model->isHideRelationships());

			Table *table_a = dynamic_cast<Table *>(db_model->getObject("table_a", ObjectType::Table));
			BaseTableView *table_a_view = dynamic_cast<BaseTableView *>(table_a->getOverlyingObject());

			QCOMPARE(table_a_view->getHiddenRelsCount(), 0);
			QVERIFY(table_a_view->getRelMarkerItem() == nullptr);
		}
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_on);
		QFile::remove(tmp_off);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_on);
	QFile::remove(tmp_off);
}

/*! \brief Accepting the hide relationships suggestion (checkAlternateSegmentation()) loads a file that
doesn't ask for it with the relationships hidden, and the override becomes the saved value too */
void ModelWidgetTest::forcingHideRelationshipsOnLoadOverridesTheFile()
{
	QString tmp_file = QDir::temp().absoluteFilePath("modelwidgettest_force_hide_rels.dbm");

	try
	{
		{
			ModelWidget model_wgt;
			DatabaseModel *db_model = model_wgt.getDatabaseModel();

			db_model->createSystemObjects(true);

			Schema *public_sch = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
			Table *table_a = createTableWithPk(db_model, "table_a", public_sch),
						*table_b = createTableWithPk(db_model, "table_b", public_sch);

			db_model->addRelationship(new Relationship(BaseRelationship::Relationship1n, table_a, table_b));
			model_wgt.saveModel(tmp_file);
		}

		DatabaseModel plain_model;
		plain_model.createSystemObjects(false);
		plain_model.loadModel(tmp_file);
		QVERIFY(!plain_model.isHideRelationships());
		QVERIFY(!plain_model.isSavedHideRelationships());

		DatabaseModel forced_model;
		forced_model.createSystemObjects(false);
		forced_model.loadModel(tmp_file, false, DatabaseModel::NoSegmentation, 0, false, nullptr, true);
		QVERIFY(forced_model.isHideRelationships());
		QVERIFY(forced_model.isSavedHideRelationships());
	}
	catch(Exception &e)
	{
		QFile::remove(tmp_file);
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}

	QFile::remove(tmp_file);
}

/*! \brief The toggle button is checked while the relationships are visible, i.e., it is the inverse of the
hide relationships option the signal and the update method carry */
void ModelWidgetTest::toggleRelsButtonIsCheckedWhileRelationshipsAreVisible()
{
	SceneInfoWidget scene_info_wgt;
	QSignalSpy spy(&scene_info_wgt, &SceneInfoWidget::s_hideRelationshipsToggled);

	//Default state: relationships visible
	QVERIFY(scene_info_wgt.toggle_rels_tb->isChecked());

	//Reflecting the model's option never emits the signal
	scene_info_wgt.updateHideRelationships(true);
	QVERIFY(!scene_info_wgt.toggle_rels_tb->isChecked());
	scene_info_wgt.updateHideRelationships(false);
	QVERIFY(scene_info_wgt.toggle_rels_tb->isChecked());
	QCOMPARE(spy.count(), 0);

	//Unchecking the button asks to hide the relationships, checking it again asks to show them
	scene_info_wgt.toggle_rels_tb->setChecked(false);
	QCOMPARE(spy.count(), 1);
	QCOMPARE(spy.at(0).at(0).toBool(), true);

	scene_info_wgt.toggle_rels_tb->setChecked(true);
	QCOMPARE(spy.count(), 2);
	QCOMPARE(spy.at(1).at(0).toBool(), false);
}

void ModelWidgetTest::tableRelsWidgetSeparatesHiddenAndCrossRelationships()
{
	try
	{
		ModelWidget model_wgt;
		Table *table_a = nullptr, *table_b = nullptr, *table_c = nullptr;
		Relationship *rel_ac = nullptr, *rel_ab = nullptr;

		buildHiddenAndCrossModel(model_wgt, table_a, table_b, table_c, rel_ac, rel_ab);

		TableRelsWidget table_rels_wgt;
		table_rels_wgt.setAttributes(model_wgt.getDatabaseModel(), table_a);

		CustomTableWidget *hidden_tab = table_rels_wgt.findChild<CustomTableWidget *>("hidden_rels_tab"),
											*cross_tab = table_rels_wgt.findChild<CustomTableWidget *>("cross_rels_tab");
		QTabWidget *tabs = table_rels_wgt.findChild<QTabWidget *>();

		QVERIFY(hidden_tab != nullptr && cross_tab != nullptr && tabs != nullptr);

		//Relationships first, cross rels. second
		QCOMPARE(tabs->count(), 2);
		QVERIFY(tabs->widget(0)->isAncestorOf(hidden_tab));
		QVERIFY(tabs->widget(1)->isAncestorOf(cross_tab));
		QCOMPARE(tabs->currentIndex(), 0);

		QCOMPARE(hidden_tab->getRowCount(), 1u);
		QCOMPARE(hidden_tab->getCellText(0, 0), rel_ac->getName());
		QCOMPARE(hidden_tab->getCellText(0, 2), table_c->getSignature(true));

		QCOMPARE(cross_tab->getRowCount(), 1u);
		QCOMPARE(cross_tab->getCellText(0, 0), rel_ab->getName());
		QCOMPARE(cross_tab->getCellText(0, 2), table_b->getSignature(true));

		//Double-clicking the name or the type cell of a row of the first tab activates that relationship too
		QSignalSpy obj_spy(&table_rels_wgt, &TableRelsWidget::s_objectActivated);

		emit hidden_tab->s_cellDoubleClicked(0, 0);
		emit hidden_tab->s_cellDoubleClicked(0, 1);
		QCOMPARE(obj_spy.count(), 2);
		QCOMPARE(obj_spy.at(0).at(0).value<BaseObject *>(), rel_ac);
		QCOMPARE(obj_spy.at(1).at(0).value<BaseObject *>(), rel_ac);

		//The related table cell activates the table on the other end instead, in both tabs
		emit hidden_tab->s_cellDoubleClicked(0, 2);
		emit cross_tab->s_cellDoubleClicked(0, 2);
		QCOMPARE(obj_spy.count(), 4);
		QCOMPARE(obj_spy.at(2).at(0).value<BaseObject *>(), table_c);
		QCOMPARE(obj_spy.at(3).at(0).value<BaseObject *>(), table_b);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

/*! \brief The grids of the relationships dialog are sortable: the relationship activated by a row must be
the one shown in it, whatever the sorting is, and the window title names the table */
void ModelWidgetTest::tableRelsWidgetKeepsTheRelationshipOfEachRowWhenSorted()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		Table *table_a = nullptr, *table_b = nullptr, *table_c = nullptr;
		Relationship *rel_ac = nullptr, *rel_ab = nullptr;

		buildHiddenAndCrossModel(model_wgt, table_a, table_b, table_c, rel_ac, rel_ab);

		Table *table_d = createTableWithPk(db_model, "table_d", dynamic_cast<Schema *>(table_a->getSchema()));
		Relationship *rel_ad = new Relationship(BaseRelationship::Relationship1n, table_a, table_d);
		db_model->addRelationship(rel_ad);

		TableRelsWidget table_rels_wgt;
		table_rels_wgt.setAttributes(db_model, table_a);

		QVERIFY(table_rels_wgt.windowTitle().contains(table_a->getSignature(true)));

		CustomTableWidget *hidden_tab = table_rels_wgt.findChild<CustomTableWidget *>("hidden_rels_tab");
		QTableWidget *tbw = hidden_tab->findChild<QTableWidget *>();
		QSignalSpy rel_spy(&table_rels_wgt, &TableRelsWidget::s_objectActivated);

		QCOMPARE(hidden_tab->getRowCount(), 2u);
		QVERIFY(tbw != nullptr);

		for(auto order : { Qt::AscendingOrder, Qt::DescendingOrder })
		{
			tbw->sortByColumn(0, order);

			for(unsigned row = 0; row < hidden_tab->getRowCount(); row++)
			{
				rel_spy.clear();
				emit hidden_tab->s_cellDoubleClicked(row, 0);

				QCOMPARE(rel_spy.count(), 1);
				QCOMPARE(rel_spy.at(0).at(0).value<BaseObject *>()->getName(), hidden_tab->getCellText(row, 0));
			}
		}

		//Descending: the relationship of table_d comes first
		rel_spy.clear();
		emit hidden_tab->s_cellDoubleClicked(0, 0);
		QCOMPARE(rel_spy.at(0).at(0).value<BaseObject *>(), rel_ad);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

//! \brief Gives access to the object handled by a form, which is a protected method
struct HandledObjectAccess: public BaseObjectWidget {
	using BaseObjectWidget::getHandledObject;
};

void ModelWidgetTest::formsOfPreAllocatedObjectsCancelOnlyWhenClosed_data()
{
	QTest::addColumn<ObjectType>("obj_type");
	QTest::addColumn<QString>("way_out");
	QTest::addColumn<bool>("change_field");

	const std::vector<std::pair<ObjectType, QString>> types {
		{ ObjectType::Relationship, "relationship" }, { ObjectType::Table, "table" },
		{ ObjectType::ForeignTable, "foreign table" }, { ObjectType::View, "view" } };

	for(const auto &[type, name] : types)
	{
		for(const QString way_out : { "keep editing", "cancel button", "escape", "close window", "apply" })
		{
			for(bool change_field : { true, false })
			{
				// Keeping the form open is only asked when some field was changed
				if(way_out == "keep editing" && !change_field)
					continue;

				QTest::newRow(QString("%1, %2%3").arg(name, way_out, change_field ? " after a change" : "").toStdString().c_str())
						<< type << way_out << change_field;
			}
		}
	}
}

/*! \brief The forms of tables, foreign tables, views and relationships allocate the new object when they're
opened. The object must be discarded only when the form is really closed: not when the user cancels and then
decides to keep editing, and always when the form is closed by any means other than applying it. */
void ModelWidgetTest::formsOfPreAllocatedObjectsCancelOnlyWhenClosed()
{
	QFETCH(ObjectType, obj_type);
	QFETCH(QString, way_out);
	QFETCH(bool, change_field);

	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		OperationList *op_list = model_wgt.getOperationList();

		db_model->createSystemObjects(true);

		Schema *schema = dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema));
		Table *table_a = new Table, *table_b = new Table;
		int idx = 0;

		for(auto &table : { table_a, table_b })
		{
			Column *col = new Column;
			Constraint *pk = new Constraint;

			table->setName(QString("table_%1").arg(idx));
			table->setSchema(schema);
			table->setPosition(QPointF(idx * 600, 0));
			col->setName("id");
			col->setType(PgSqlType("integer"));
			table->addColumn(col);
			pk->setName(QString("table_%1_pk").arg(idx++));
			pk->setConstraintType(ConstraintType::PrimaryKey);
			pk->addColumn(table->getColumn("id"), Constraint::SourceCols);
			table->addConstraint(pk);
			db_model->addTable(table);
		}

		size_t obj_count = db_model->getObjectList(obj_type)->size();
		unsigned op_count = op_list->getCurrentSize();
		QAction rel_action;
		int rejections = 0, apply_errors = 0;
		bool form_found = false, kept_object = false, kept_open = false;
		// The form lives on the stack of the method that opens it, so the pointer is cleared when it is destroyed
		QPointer<BaseForm> form;

		// Rejects any message box opened over the form
		auto close_message_box = [&form](bool accept) {
			QDialog *box = qobject_cast<QDialog *>(qApp->activeModalWidget());

			if(!box || box == form)
				return false;

			if(accept)
				box->accept();
			else
				box->reject();

			return true;
		};

		/* Each step has its own timer, started before the form is shown, so it runs even inside
		 * the event loop of a message box opened by a previous step */
		QTimer::singleShot(100, &model_wgt, [&](){
			form = qobject_cast<BaseForm *>(qApp->activeModalWidget());

			if(!form)
				return;

			form_found = true;
			connect(form.data(), &QDialog::rejected, form.data(), [&rejections](){ rejections++; });

			if(change_field)
				form->findChild<QLineEdit *>("name_edt")->setText("renamed_object");

			if(way_out == "cancel button" || way_out == "keep editing")
				form->reject_btn->click();
			else if(way_out == "escape")
				QTest::keyClick(form.data(), Qt::Key_Escape);
			else if(way_out == "close window")
				form->close();
			else
				form->accept_btn->click();
		});

		// Answers the confirmation about discarding the changes
		QTimer::singleShot(400, &model_wgt, [&](){
			if(way_out != "apply")
				close_message_box(way_out != "keep editing");
			else if(close_message_box(false))
				apply_errors++;
		});

		QTimer::singleShot(700, &model_wgt, [&](){
			if(way_out != "keep editing" || !form || !form->isVisible())
				return;

			kept_open = true;
			kept_object = (form->findChild<BaseObjectWidget *>()->*&HandledObjectAccess::getHandledObject)() != nullptr;

			// Applying the form without its object would crash, so it's only done when the object was kept
			if(kept_object)
				form->accept_btn->click();
		});

		// Closes what is still open: forms that can't be applied with the default values (error message)
		QTimer::singleShot(1000, &model_wgt, [&](){
			if(close_message_box(false))
				apply_errors++;
		});

		QTimer::singleShot(1300, &model_wgt, [&](){
			if(form && form->isVisible())
				form->reject_btn->click();
		});

		QTimer::singleShot(1600, &model_wgt, [&](){
			close_message_box(true);
		});

		if(obj_type == ObjectType::Relationship)
		{
			dynamic_cast<BaseObjectView *>(table_a->getOverlyingObject())->setSelected(true);
			dynamic_cast<BaseObjectView *>(table_b->getOverlyingObject())->setSelected(true);
			QMetaObject::invokeMethod(&model_wgt, "configureObjectSelection", Qt::DirectConnection);
			rel_action.setData(static_cast<unsigned>(ObjectType::Relationship) +
												 static_cast<unsigned>(BaseRelationship::Relationship1n));
			QObject::connect(&rel_action, SIGNAL(triggered(bool)), &model_wgt, SLOT(addNewObject()));
			rel_action.trigger();
		}
		else
			model_wgt.showObjectForm(obj_type, nullptr, schema, QPointF(300, 600));

		// The remaining timers of a form closed early run now, harmlessly
		QTest::qWait(1900);

		QVERIFY(form_found);
		QVERIFY(!op_list->isOperationChainStarted());

		if(way_out == "keep editing")
		{
			QVERIFY(kept_open);
			QVERIFY2(kept_object, "the object must be kept while the user goes on editing the form");
		}

		bool applied = (way_out == "apply" || way_out == "keep editing") && apply_errors == 0;

		if(applied)
		{
			QCOMPARE(db_model->getObjectList(obj_type)->size(), obj_count + 1);
			QCOMPARE(rejections, 0);
		}
		else
		{
			QCOMPARE(db_model->getObjectList(obj_type)->size(), obj_count);
			QCOMPARE(op_list->getCurrentSize(), op_count);
			QCOMPARE(rejections, 1);
		}

		// Tables and relationships can be applied with the default values plus a name
		if((way_out == "apply" || way_out == "keep editing") &&
				(obj_type == ObjectType::Relationship || (obj_type == ObjectType::Table && change_field)))
			QCOMPARE(apply_errors, 0);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void ModelWidgetTest::cancelingTheFormOfAnExistingTableRevertsItsChanges_data()
{
	QTest::addColumn<QString>("way_out");

	for(const QString way_out : { "cancel button", "escape", "close window" })
		QTest::newRow(way_out.toStdString().c_str()) << way_out;
}

void ModelWidgetTest::cancelingTheFormOfAnExistingTableRevertsItsChanges()
{
	QFETCH(QString, way_out);

	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();
		OperationList *op_list = model_wgt.getOperationList();

		db_model->createSystemObjects(true);

		Table *table = new Table;
		table->setName("existing_table");
		table->setSchema(dynamic_cast<Schema *>(db_model->getObject("public", ObjectType::Schema)));
		db_model->addTable(table);

		unsigned op_count = op_list->getCurrentSize();
		bool form_found = false;

		QTimer::singleShot(100, &model_wgt, [&](){
			QPointer<BaseForm> form = qobject_cast<BaseForm *>(qApp->activeModalWidget());

			if(!form)
				return;

			form_found = true;

			// A column created while the form is open, as the sub-forms of the table do
			Column *col = new Column;
			col->setName("new_column");
			col->setType(PgSqlType("integer"));
			table->addColumn(col);
			op_list->registerObject(col, Operation::ObjCreated, -1, table);

			if(way_out == "cancel button")
				form->reject_btn->click();
			else if(way_out == "escape")
				QTest::keyClick(form.data(), Qt::Key_Escape);
			else
				form->close();
		});

		model_wgt.showObjectForm(ObjectType::Table, table, table->getSchema());
		QTest::qWait(300);

		QVERIFY(form_found);
		QCOMPARE(table->getColumnCount(), 0u);
		QCOMPARE(op_list->getCurrentSize(), op_count);
		QVERIFY(!op_list->isOperationChainStarted());
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void ModelWidgetTest::switchingSceneUpdatesTheOpenedOverview()
{
	try
	{
		ModelWidget model_wgt;
		DatabaseModel *db_model = model_wgt.getDatabaseModel();

		db_model->setSegmentationMode(DatabaseModel::SegBySchema);
		db_model->createSystemObjects(true);

		for(const QString name : { "small", "big" })
		{
			Schema *schema = new Schema;
			schema->setName(name);
			db_model->addSchema(schema);

			Table *table = new Table;
			table->setName(name + "_table");
			table->setSchema(schema);
			table->setPosition(QPointF(300, 300));
			db_model->addTable(table);
		}

		model_wgt.resize(1200, 800);
		model_wgt.show();

		int small_idx = model_wgt.getSceneNames().indexOf("small"),
				big_idx = model_wgt.getSceneNames().indexOf("big");

		QVERIFY(small_idx >= 0 && big_idx >= 0);

		// The scenes cover areas of different positions and sizes
		model_wgt.getScenes().at(small_idx)->setSceneRect(QRectF(0, 0, 800, 600));
		model_wgt.getScenes().at(big_idx)->setSceneRect(QRectF(250, 150, 2800, 1700));
		model_wgt.setActiveScene(small_idx);

		ModelOverviewWidget overview, new_overview;
		overview.show(&model_wgt);
		QSize small_size = overview.size();

		// The overview opened before the switch must be the same as one opened after it
		model_wgt.setActiveScene(big_idx);
		new_overview.show(&model_wgt);
		QTest::qWait(100);

		QVERIFY(overview.size() != small_size);
		QCOMPARE(overview.size(), new_overview.size());
		QCOMPARE(overview.viewport_frm->geometry(), new_overview.viewport_frm->geometry());
		QCOMPARE(overview.scene_bg_lbl->pixmap().toImage(), new_overview.scene_bg_lbl->pixmap().toImage());
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void ModelWidgetTest::displaysMdmModelerIdentityWithoutUpdateChecks()
{
	MainWindow window;
	window.initMainWindow();
	QCOMPARE(window.windowTitle(), QStringLiteral("MDM Modeler 0.1.0"));
	const auto *product = window.findChild<QLabel *>("product_name_lbl");
	QVERIFY(product);
	QCOMPARE(product->text(), window.windowTitle());

	const auto *about = window.findChild<AboutWidget *>();
	QVERIFY(about);
	const auto *version = about->findChild<QLabel *>("pgmodeler_ver_lbl");
	QVERIFY(version);
	QCOMPARE(version->text(), QStringLiteral("v0.1.0"));

	const auto *check_action = window.findChild<QAction *>("action_check_update");
	QVERIFY(check_action);
	QVERIFY(!check_action->isVisible());
	QVERIFY(!check_action->isEnabled());
	QVERIFY(!window.findChild<UpdateNotifierWidget *>());

	GeneralConfigWidget settings;
	const auto *check = settings.findChild<QCheckBox *>("check_update_chk");
	QVERIFY(check);
	QVERIFY(check->isHidden());
	QVERIFY(!check->isChecked());
	QCOMPARE(GlobalAttributes::PgModelerVersion, QStringLiteral("2.0.1"));
}

void ModelWidgetTest::createsRootAndNestedModulesFromToolbar()
{
	MainWindow window;
	window.initMainWindow();
	window.resize(1600, 900);
	window.show();
	window.addModel();
	auto *widget = window.getCurrentModel();
	QVERIFY(widget);
	auto *model = widget->getDatabaseModel();
	auto *toolbar = window.findChild<QToolBar *>("tools_acts_tb");
	QVERIFY(toolbar);
	const auto action_named = [&](const QString &name) -> QAction * {
		for(auto *action : toolbar->actions())
			if(action->objectName() == name)
				return action;
		return nullptr;
	};
	const QStringList actions {"mdm_membership", "mdm_ownership", "mdm_ownership_outside_path", "mdm_descriptive",
							   "mdm_reference"};
	QSet<qint64> icons;
	for(const auto &name : actions)
	{
		auto *action = action_named(name);
		QVERIFY(action);
		auto *button = qobject_cast<QToolButton *>(toolbar->widgetForAction(action));
		QVERIFY(button);
		QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonIconOnly);
		QVERIFY(!action->icon().isNull());
		icons.insert(action->icon().cacheKey());
	}
	QCOMPARE(icons.size(), 5);
	QVERIFY(!widget->findChild<QAction *>("mdm_descriptive_outside_path"));
	const auto module_action = action_named("mdm_new_module");
	QVERIFY(module_action);
	auto *module_button = qobject_cast<QToolButton *>(toolbar->widgetForAction(module_action));
	QVERIFY(module_button);
	QVERIFY(module_button->isEnabled());
	QCoreApplication::processEvents();

	const auto descriptionFollows = [](QDialog *form, const char *description, const char *previous) {
		auto *previous_field = form->findChild<QWidget *>(previous);
		auto *description_field = form->findChild<QPlainTextEdit *>(description);
		if(!previous_field || !description_field || previous_field->parentWidget() != description_field->parentWidget())
			return false;
		auto *layout = qobject_cast<QFormLayout *>(previous_field->parentWidget()->layout());
		if(!layout)
			return false;
		int prior_row = -1, description_row = -1;
		QFormLayout::ItemRole role;
		layout->getWidgetPosition(previous_field, &prior_row, &role);
		layout->getWidgetPosition(description_field, &description_row, &role);
		return prior_row >= 0 && description_row == prior_row + 1;
	};

	using Mdm::TableKind;
	struct Scenario { QString name, mnemonic, path, table, key, key_type; TableKind kind; unsigned columns; };
	const Scenario scenarios[] = {
		{"customer", "cus", "", "customer", "cus_", "bigint", TableKind::Business, 6},
		{"attribute", "atr", "cus", "cus_attribute_m", "cusatr_", "integer", TableKind::Namespace, 1},
		{"status", "sts", "", "status_d", "sts_", "integer", TableKind::Dictionary, 8},
		{"rating", "rat", "", "rating_d", "rat_", "integer", TableKind::Dictionary, 11},
		{"category", "cat", "", "category_e", "cat_", "smallint", TableKind::Enum, 3},
		{"history", "his", "", "history_r", "his_", "bigint", TableKind::Register, 3},
		{"postalAddress", "adr", "cusatr", "cusatr_postalAddress", "cusatradr_", "bigint", TableKind::Business, 6}
	};
	for(const auto &scenario : scenarios)
	{
		bool path_found = false, foreign_key_visible = true, description_below_mnemonic = false;
		bool effectivity_defaults_correct = true;
		QString preview, error, key_type;
		int default_kind = -1, kind_count = 0;
		QTimer::singleShot(0, &window, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form || form->objectName() != "mdm_module_form")
				return;
			form->findChild<QLineEdit *>("mdm_module_name")->setText(scenario.name);
			form->findChild<QLineEdit *>("mdm_module_mnemonic")->setText(scenario.mnemonic);
			description_below_mnemonic = descriptionFollows(form, "mdm_table_description", "mdm_module_mnemonic");
			auto *purpose = form->findChild<QButtonGroup *>("mdm_module_purpose");
			default_kind = purpose->checkedId();
			kind_count = purpose->buttons().size();
			purpose->button(static_cast<int>(scenario.kind))->setChecked(true);
			const bool has_effectivity = scenario.kind == TableKind::Business || scenario.kind == TableKind::Dictionary;
			auto *no_overlap = form->findChild<QCheckBox *>("mdm_optional_no_overlap");
			auto *unique_effectivity = form->findChild<QCheckBox *>("mdm_optional_effectivity_unique");
			effectivity_defaults_correct &= no_overlap && !no_overlap->isChecked() && !no_overlap->isEnabled();
			effectivity_defaults_correct &= unique_effectivity && !unique_effectivity->isChecked() && !unique_effectivity->isEnabled();
			for(const QString &column : {QString("effectiveDate"), QString("expiryDate"), QString("effectiveDati"), QString("expiryDati")})
			{
				auto *include = form->findChild<QCheckBox *>("mdm_optional_" + column);
				auto *not_null = form->findChild<QCheckBox *>("mdm_optional_not_null_" + column);
				effectivity_defaults_correct &= include && not_null && include->isVisible() == has_effectivity &&
						!include->isChecked() && !not_null->isChecked() && !not_null->isEnabled();
				if(include && not_null && ((scenario.name == "rating" && column.endsWith("Dati")) ||
									   (scenario.name == "customer" && column == "expiryDate") ||
									   (scenario.name == "postalAddress" && column == "effectiveDati")))
				{
					include->setChecked(true);
					if(column.endsWith("Date"))
						not_null->setChecked(true);
				}
			}
			if(scenario.name == "rating")
				effectivity_defaults_correct &= no_overlap->isChecked() && !no_overlap->isEnabled() && !unique_effectivity->isEnabled() &&
						!form->findChild<QCheckBox *>("mdm_optional_effectiveDate")->isEnabled();
			if(scenario.name == "customer" || scenario.name == "postalAddress")
				effectivity_defaults_correct &= !no_overlap->isEnabled() && !unique_effectivity->isEnabled() && unique_effectivity->isChecked();
			if(scenario.name == "status")
				form->findChild<QCheckBox *>("mdm_optional_active")->setChecked(false);
			auto *paths = form->findChild<QComboBox *>("mdm_module_parent");
			const int index = paths->findData(scenario.path);
			path_found = index >= 0;
			paths->setCurrentIndex(index);
			key_type = form->findChild<QLabel *>("mdm_key_type")->text();
			preview = form->findChild<QLabel *>("mdm_name_preview")->text();
			const auto fk_options = form->findChild<QCheckBox *>("mdm_mandatory");
			foreign_key_visible = fk_options && fk_options->isVisible();
			auto *accept = form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
			if(scenario.name == "postalAddress")
			{
				auto *name = form->findChild<QLineEdit *>("mdm_module_name");
				for(const auto *invalid : {"PostalAddress", "postal_address"})
				{
					name->setText(invalid);
					accept->click();
					if(form->result() == QDialog::Accepted)
					{
						error = QString("Accepted invalid module name %1").arg(invalid);
						return;
					}
				}
				name->setText(scenario.name);
			}
			accept->click();
			if(form->result() != QDialog::Accepted)
			{
				error = form->findChild<QLabel *>("mdm_form_error")->text();
				form->reject();
			}
		});
		QTest::mouseClick(module_button, Qt::LeftButton);
		QVERIFY(path_found);
		QVERIFY(description_below_mnemonic);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(!foreign_key_visible);
		QVERIFY(effectivity_defaults_correct);
		QCOMPARE(default_kind, static_cast<int>(TableKind::Business));
		QCOMPARE(kind_count, 6);
		QCOMPARE(key_type, scenario.key_type);
		QVERIFY(preview.contains(scenario.table));
		QVERIFY(preview.contains(scenario.key));
		auto *table = model->getTable(QStringLiteral("public.") + scenario.table);
		QVERIFY(table && table->getPrimaryKey());
		QCOMPARE(table->getColumnCount(), scenario.columns);
		QCOMPARE(table->getPrimaryKey()->getColumn(0, Constraint::SourceCols)->getName(), scenario.key);
		QCOMPARE(~table->getPrimaryKey()->getColumn(0, Constraint::SourceCols)->getType(), scenario.key_type);
		QCOMPARE(table->getPrimaryKey()->getName(), scenario.key);
	}

	QCOMPARE(model->getObjectCount(ObjectType::BaseRelationship), 0u);
	widget->getOperationList()->undoOperation();
	QVERIFY(!model->getTable("public.cusatr_postalAddress"));
	widget->getOperationList()->redoOperation();
	QVERIFY(model->getTable("public.cusatr_postalAddress"));

	auto *dictionary = model->getTable("public.status_d");
	QVERIFY(dictionary && dictionary->getColumn("createdDati") && dictionary->getColumn("changedDati"));
	const auto check_column = [](Table *table, const QString &name, const QString &type, bool required) {
		QVERIFY(table);
		auto *column = table->getColumn(name);
		QVERIFY2(column, qPrintable(name));
		QCOMPARE(column->getType().getTypeSql(), type);
		QCOMPARE(column->isNotNull(), required);
	};
	check_column(dictionary, "name", "varchar(120)", true);
	check_column(dictionary, "stdusr_created", "bigint", true);
	check_column(dictionary, "stdusr_changed", "bigint", false);
	check_column(dictionary, "createdDati", "timestamp with time zone", true);
	check_column(dictionary, "changedDati", "timestamp with time zone", false);
	check_column(dictionary, "description", "varchar(2000)", false);
	check_column(dictionary, "ordinal", "integer", true);
	QVERIFY(Mdm::standardDictionaryUnique(dictionary, "ordinal"));
	QCOMPARE(static_cast<TableView *>(dictionary->getOverlyingObject())->diagramConstraintCount(), 2);
	auto *rating = model->getTable("public.rating_d");
	QVERIFY(!rating->getColumn("effectiveDate"));
	check_column(rating, "effectiveDati", "timestamptz", false);
	check_column(rating, "expiryDati", "timestamptz", false);
	QVERIFY(Mdm::standardEffectivityConstraint(rating));
	QVERIFY(rating->getConstraint("effectivity_ac"));
	QCOMPARE(static_cast<TableView *>(rating->getOverlyingObject())->diagramConstraintCount(), 2);
	QVERIFY(Mdm::hasOnlyCatalogColumns(rating));
	auto *customer = model->getTable("public.customer");
	check_column(customer, "expiryDate", "date", true);
	auto *customer_date_key = customer->getConstraint("cus_expiryDate_au");
	QVERIFY(customer_date_key && customer_date_key->getConstraintType() == ConstraintType::Unique);
	QCOMPARE(customer_date_key->getColumns(Constraint::SourceCols), (std::vector<Column *>{customer->getColumn("expiryDate")}));
	auto *postal_address = model->getTable("public.cusatr_postalAddress");
	check_column(postal_address, "effectiveDati", "timestamptz", false);
	QVERIFY(postal_address->getConstraint("cusatradr_effectiveDati_au"));
	QVERIFY(!customer->getColumn("expiryDati"));
	QVERIFY(!Mdm::standardEffectivityConstraint(customer));
	QVERIFY(!dictionary->getColumn("effectiveDate"));
	check_column(rating, "description", "varchar(2000)", false);
	check_column(rating, "ordinal", "integer", true);
	check_column(rating, "activeFlag", "boolean", true);
	for(const auto *name : {"ordinal", "activeFlag"})
	{
		const bool active_flag = QString(name) == "activeFlag";
		auto *column = rating->getColumn(name);
		column->setNotNull(false);
		if(active_flag)
			column->setType(PgSqlType("text"));
		ColumnWidget editor;
		editor.setAttributes(model, widget->getOperationList(), rating, column);
		auto *not_null = editor.findChild<QCheckBox *>("notnull_chk");
		QVERIFY(not_null->isChecked());
		QVERIFY(!not_null->isEnabled());
		auto *type = editor.findChild<PgSQLTypeWidget *>();
		QCOMPARE(type->isEnabled(), !active_flag);
		if(active_flag)
			QCOMPARE(type->getPgSQLType().getTypeSql(), QString("boolean"));
		editor.applyConfiguration();
		check_column(rating, name, active_flag ? "boolean" : "integer", true);
	}
	auto *category = model->getTable("public.category_e");
	check_column(category, "label", "varchar(60)", true);
	check_column(category, "code", "text", true);
	QSet<QString> visible_columns;
	for(auto *item : widget->getScene()->items())
	{
		auto *row = dynamic_cast<TableObjectView *>(item);
		auto *column = row && row->isVisible() ? dynamic_cast<Column *>(row->getUnderlyingObject()) : nullptr;
		if(column && column->getParentTable() == dictionary)
			visible_columns.insert(column->getName());
	}
	const QSet<QString> dictionary_columns {"name", "description", "ordinal"};
	QCOMPARE(visible_columns, dictionary_columns);
	const auto add_column = [&](const QString &name, const QString &type) {
		auto *column = new Column;
		column->setName(name);
		column->setType(PgSqlType::parseString(type));
		dictionary->addColumn(column);
	};
	add_column("shortLabel", "varchar(51)");
	add_column("priority", "integer");
	bool quick_form_found = false, quick_default_optional = false, description_below_optional = false;
	QTimer::singleShot(0, &window, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form || form->objectName() != "mdm_column_form")
			return;
		quick_form_found = true;
		quick_default_optional = form->findChild<QCheckBox *>("mdm_column_optional")->isChecked();
		description_below_optional = descriptionFollows(form, "mdm_column_description", "mdm_column_optional");
		form->findChild<QLineEdit *>("mdm_column_name")->setText("notePreview");
		form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
		if(form->result() != QDialog::Accepted)
			form->reject();
	});
	widget->showObjectForm(ObjectType::Column, nullptr, dictionary);
	QVERIFY(quick_form_found);
	QVERIFY(quick_default_optional);
	QVERIFY(description_below_optional);
	QVERIFY(dictionary->getColumn("notePreview"));
	QVERIFY(!dictionary->getColumn("notePreview")->isNotNull());
	bool defaults_unchecked = true;
	int candidates = 0;
	QString translation_error;
	QTimer::singleShot(0, &window, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form || form->objectName() != "mdm_module_form")
			return;
		form->findChild<QButtonGroup *>("mdm_module_purpose")->button(static_cast<int>(TableKind::Translation))->setChecked(true);
		auto *owners = form->findChild<QComboBox *>("mdm_translated_table");
		owners->setCurrentIndex(owners->findData(dictionary->getSignature()));
		auto *columns = form->findChild<QListWidget *>("mdm_translated_columns");
		candidates = columns->count();
		for(int row = 0; row < candidates; ++row)
		{
			auto *item = columns->item(row);
			defaults_unchecked &= item->checkState() == Qt::Unchecked;
			const auto name = item->data(Qt::UserRole).toString();
			if(name != "description" && name != "notePreview")
				item->setCheckState(Qt::Checked);
		}
		form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
		if(form->result() != QDialog::Accepted)
		{
			translation_error = form->findChild<QLabel *>("mdm_form_error")->text();
			form->reject();
		}
	});
	QTest::mouseClick(module_button, Qt::LeftButton);
	QVERIFY2(translation_error.isEmpty(), qPrintable(translation_error));
	QCOMPARE(candidates, 4);
	QVERIFY(defaults_unchecked);
	auto *extension = model->getTable("public.status_l");
	QVERIFY(extension);
	QCOMPARE(Mdm::translationOwner(extension), dictionary);
	QCOMPARE(extension->getPrimaryKey()->getName(), QStringLiteral("sts_l_"));
	check_column(extension, "sts__", "integer", true);
	check_column(dictionary, "name", "varchar(120)", true);
	check_column(extension, "name", "varchar(120)", false);
	QCOMPARE(extension->getColumn("shortLabel")->isNotNull(), false);
	QCOMPARE(extension->getColumn("shortLabel")->getType().getLength(), 51u);
	QVERIFY(!extension->getColumn("description"));
	check_column(extension, "languageCode", "varchar(35)", true);
	QVERIFY(!extension->getColumn("changedDati")->isNotNull());
	QVERIFY(extension->getConstraint("sts_l_language_au"));
	QVERIFY(extension->getIndex("sts_l0___f"));

	const auto edit_standard_columns = [&](Table *table, const std::initializer_list<std::pair<QString, bool>> &options) {
		bool found = false;
		QString error;
		QTimer::singleShot(0, &window, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form)
				return;
			auto *tab = form->findChild<QWidget *>("mdm_standard_columns_tab");
			auto *tabs = form->findChild<QTabWidget *>("attributes_tbw");
			if(!tab || !tabs || tabs->widget(1) != tab || tabs->widget(0)->objectName() != "columns_tab" ||
					tabs->widget(2)->objectName() != "general_tab")
			{
				form->reject();
				return;
			}
			for(const auto &[name, checked] : options)
			{
				auto *box = tab->findChild<QCheckBox *>("mdm_standard_" + name);
				if(!box || box->isChecked() == checked)
				{
					form->reject();
					return;
				}
				box->setChecked(checked);
			}
			found = true;
			form->findChild<QPushButton *>("accept_btn")->click();
			if(form->result() != QDialog::Accepted)
			{
				for(auto *label : tab->findChildren<QLabel *>())
					if(label->isVisible())
						error += label->text() + '\n';
				form->reject();
			}
		});
		widget->showObjectForm(ObjectType::Table, table);
		QVERIFY(found);
		QVERIFY2(error.isEmpty(), qPrintable(error));
	};
	edit_standard_columns(dictionary, {{"effectiveDate", true}, {"lastExpiryDate", true}, {"not_null_lastExpiryDate", true}});
	check_column(dictionary, "effectiveDate", "date", false);
	check_column(dictionary, "lastExpiryDate", "date", true);
	QVERIFY(dictionary->getConstraint("sts_effectiveDate_au")->isNullsNotDistinct());
	QVERIFY(dictionary->getConstraint("effectivity_ac"));
	edit_standard_columns(dictionary, {{"lastExpiryDate", false}, {"effectiveDate", false}});
	edit_standard_columns(dictionary, {{"effectiveDati", true}, {"not_null_effectiveDati", true}, {"lastExpiryDati", true}});
	check_column(dictionary, "effectiveDati", "timestamptz", true);
	check_column(dictionary, "lastExpiryDati", "timestamptz", false);
	QVERIFY(dictionary->getConstraint("sts_effectiveDati_au")->isNullsNotDistinct());
	QVERIFY(dictionary->getConstraint("effectivity_ac"));
	edit_standard_columns(dictionary, {{"lastExpiryDati", false}, {"effectiveDati", false}});
	edit_standard_columns(dictionary, {{"effectiveDate", true}, {"not_null_effectiveDate", true}});
	check_column(dictionary, "effectiveDate", "date", true);
	QVERIFY(dictionary->getConstraint("sts_effectiveDate_au"));
	edit_standard_columns(dictionary, {{"expiryDate", true}});
	QVERIFY(!dictionary->getConstraint("sts_effectiveDate_au") && !dictionary->getConstraint("sts_expiryDate_au"));
	auto *effectivity = Mdm::standardEffectivityConstraint(dictionary);
	QVERIFY(effectivity);
	QCOMPARE(effectivity->getExcludeElement(0).getExpression(), QStringLiteral("daterange(\"effectiveDate\", \"expiryDate\", '[]')"));
	edit_standard_columns(dictionary, {{"not_null_effectiveDate", false}});
	check_column(dictionary, "effectiveDate", "date", false);
	widget->getOperationList()->undoOperation();
	check_column(dictionary, "effectiveDate", "date", true);
	widget->getOperationList()->redoOperation();
	check_column(dictionary, "effectiveDate", "date", false);
	edit_standard_columns(dictionary, {{"effectiveDate", false}});
	QVERIFY(!dictionary->getColumn("effectiveDate"));
	QVERIFY(!Mdm::standardEffectivityConstraint(dictionary));
	QVERIFY(dictionary->getConstraint("sts_expiryDate_au"));
	widget->getOperationList()->undoOperation();
	QVERIFY(dictionary->getColumn("effectiveDate") && Mdm::standardEffectivityConstraint(dictionary));
	QVERIFY(!dictionary->getConstraint("sts_expiryDate_au"));
	widget->getOperationList()->redoOperation();
	QVERIFY(!Mdm::standardEffectivityConstraint(dictionary));
	QVERIFY(dictionary->getConstraint("sts_expiryDate_au"));
	edit_standard_columns(dictionary, {{"expiryDate", false}});
	QVERIFY(!dictionary->getColumn("expiryDate") && !dictionary->getConstraint("sts_expiryDate_au"));
	edit_standard_columns(dictionary, {{"ordinal", false}, {"activeFlag", true}});
	QVERIFY(!dictionary->getColumn("ordinal"));
	QVERIFY(!dictionary->getConstraint("sts_ordinal_au"));
	check_column(dictionary, "activeFlag", "boolean", true);
	widget->getOperationList()->undoOperation();
	check_column(dictionary, "ordinal", "integer", true);
	QVERIFY(Mdm::standardDictionaryUnique(dictionary, "ordinal"));
	QVERIFY(!dictionary->getColumn("activeFlag"));

	bool quick_standard_fields_locked = false;
	QTimer::singleShot(0, &window, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form || form->objectName() != "mdm_column_form")
			return;
		form->findChild<QLineEdit *>("mdm_column_name")->setText("activeFlag");
		auto *type = form->findChild<QComboBox *>("mdm_column_type");
		auto *optional = form->findChild<QCheckBox *>("mdm_column_optional");
		quick_standard_fields_locked = !optional->isEnabled() && !optional->isChecked() &&
									   !type->isEnabled() && type->currentText() == "boolean";
		form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
		if(form->result() != QDialog::Accepted)
			form->reject();
	});
	widget->showObjectForm(ObjectType::Column, nullptr, dictionary);
	QVERIFY(quick_standard_fields_locked);
	check_column(dictionary, "activeFlag", "boolean", true);
	QCOMPARE(static_cast<TableView *>(dictionary->getOverlyingObject())->diagramConstraintCount(), 0);

	// Simulate a model saved by a version which copied NOT NULL from the main table.
	extension->getColumn("name")->setNotNull(true);
	edit_standard_columns(extension, {});
	check_column(extension, "name", "varchar(120)", false);
	check_column(dictionary, "name", "varchar(120)", true);
	widget->getOperationList()->undoOperation();
	check_column(extension, "name", "varchar(120)", true);
	widget->getOperationList()->redoOperation();
	check_column(extension, "name", "varchar(120)", false);

	edit_standard_columns(extension, {{"name", false}, {"description", true}});
	QVERIFY(!extension->getColumn("name"));
	check_column(extension, "description", "varchar(2000)", false);
	check_column(extension, "languageCode", "varchar(35)", true);
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto file = directory.filePath("standard-columns.dbm");
	widget->saveModel(file);
	DatabaseModel restored;
	restored.createSystemObjects(false);
	restored.loadModel(file);
	check_column(restored.getTable("public.rating_d"), "effectiveDati", "timestamptz", false);
	QVERIFY(Mdm::standardEffectivityConstraint(restored.getTable("public.rating_d")));
	check_column(restored.getTable("public.customer"), "expiryDate", "date", true);
	QVERIFY(restored.getTable("public.customer")->getConstraint("cus_expiryDate_au"));
	auto *restored_dictionary = restored.getTable("public.status_d");
	check_column(restored_dictionary, "activeFlag", "boolean", true);
	check_column(restored_dictionary, "ordinal", "integer", true);
	check_column(restored_dictionary, "description", "varchar(2000)", false);
	auto *restored_extension = restored.getTable("public.status_l");
	QVERIFY(restored_extension);
	QVERIFY(!restored_extension->getColumn("name"));
	check_column(restored_extension, "description", "varchar(2000)", false);
	check_column(restored_extension, "languageCode", "varchar(35)", true);
	widget->getOperationList()->undoOperation();
	check_column(extension, "name", "varchar(120)", false);
	QVERIFY(!extension->getColumn("description"));
	edit_standard_columns(extension, {{"name", false}});
	QVERIFY(!extension->getColumn("name"));
	edit_standard_columns(extension, {{"name", true}});
	check_column(extension, "name", "varchar(120)", false);
	check_column(dictionary, "name", "varchar(120)", true);

	auto *user = new Table;
	user->setName("std_user");
	user->setSchema(dictionary->getSchema());
	auto *user_key = new Column;
	user_key->setName("stdusr_");
	user_key->setType(PgSqlType("integer"));
	user->addColumn(user_key);
	auto *user_pk = new Constraint;
	user_pk->setName("stdusr_");
	user_pk->setConstraintType(ConstraintType::PrimaryKey);
	user_pk->addColumn(user_key, Constraint::SourceCols);
	user->addConstraint(user_pk);
	model->addTable(user);
	auto *history = model->getTable("public.history_r");
	QVERIFY(history);
	edit_standard_columns(history, {{"stdusr_changed", true}});
	check_column(history, "stdusr_changed", "integer", false);
	check_column(history, "changedDati", "timestamp with time zone", false);
	QVERIFY(!history->getConstraint("his_stdusr_changed"));
	QVERIFY(!history->getIndex("his_stdusr_changed_f"));
	edit_standard_columns(history, {{"stdusr_changed", false}});
	QVERIFY(!history->getConstraint("his_stdusr_changed"));
	QVERIFY(!history->getIndex("his_stdusr_changed_f"));
	QVERIFY(!history->getColumn("stdusr_changed"));
	QVERIFY(!history->getColumn("changedDati"));
	check_column(history, "createdDati", "timestamp with time zone", true);
	widget->getOperationList()->undoOperation();
	QVERIFY(!history->getConstraint("his_stdusr_changed"));
	QVERIFY(!history->getIndex("his_stdusr_changed_f"));
	widget->setModified(false);
}

static void verifyUpstreamMdmExport(const QString &file, bool expected_fk)
{
	const auto upstream_cli = qEnvironmentVariable("MDM_UPSTREAM_CLI");
	if(upstream_cli.isEmpty())
		return;
	const auto sql_file = file + QStringLiteral(".sql");
	QProcess exporter;
	auto environment = QProcessEnvironment::systemEnvironment();
#ifdef Q_OS_WIN
	environment.insert("PATH", environment.value("SystemRoot") + "\\System32");
#endif
	exporter.setProcessEnvironment(environment);
	exporter.start(upstream_cli, {"--export-to-file", "--input", file, "--output", sql_file});
	QVERIFY2(exporter.waitForFinished(10000), qPrintable(exporter.errorString()));
	QVERIFY2(exporter.exitCode() == 0, exporter.readAllStandardOutput().constData());
	QCOMPARE(UtilsNs::loadFile(sql_file).contains("FOREIGN KEY"), expected_fk);
}

void ModelWidgetTest::createsMdmColumnsWithTypeParameters() try
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	auto *table = new Table;
	table->setName("invoice");
	table->setSchema(model->getObject("public", ObjectType::Schema));
	auto *id = new Column;
	id->setName("inv_");
	id->setType(PgSqlType("bigint"));
	table->addColumn(id);
	auto *pk = new Constraint;
	pk->setName(id->getName());
	pk->setConstraintType(ConstraintType::PrimaryKey);
	pk->addColumn(id, Constraint::SourceCols);
	table->addConstraint(pk);
	model->addTable(table);

	const auto add_column = [&](const QString &name, const QString &type_name, int size, int decimals) {
		bool configured = false, rejected_invalid_scale = false;
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form || form->objectName() != "mdm_column_form")
				return;
			const auto close_on_failure = qScopeGuard([&]() {
				if(form->result() != QDialog::Accepted)
					form->reject();
			});
			auto *type = form->findChild<QComboBox *>("mdm_column_type");
			auto *length = form->findChild<QLineEdit *>("mdm_column_length");
			auto *precision = form->findChild<QLineEdit *>("mdm_column_precision");
			auto *scale = form->findChild<QLineEdit *>("mdm_column_scale");
			QVERIFY(type && length && precision && scale);
			QCOMPARE(type->currentText(), QString("varchar"));
			QVERIFY(length->isVisible() && !precision->isVisible() && !scale->isVisible());
			QVERIFY(length->text().isEmpty() && precision->text().isEmpty() && scale->text().isEmpty());
			form->findChild<QLineEdit *>("mdm_column_name")->setText(name);
			type->setCurrentText(type_name);
			QCOMPARE(length->isVisible(), type_name == "varchar");
			QCOMPARE(precision->isVisible(), type_name == "numeric");
			QCOMPARE(scale->isVisible(), type_name == "numeric");
			auto *accept = form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
			if(type_name == "varchar")
			{
				length->setFocus();
				QTest::keyClicks(length, QString::number(size > 0 ? size : 9));
				if(size == 0)
					QTest::keyClick(length, Qt::Key_Backspace);
				QCOMPARE(length->text(), size > 0 ? QString::number(size) : QString());
			}
			else if(type_name == "numeric")
			{
				scale->setFocus();
				QTest::keyClicks(scale, QString::number(size + 1));
				accept->click();
				QVERIFY(form->isVisible() && !table->getColumn(name));
				if(size > 0)
				{
					QTest::keyClicks(precision, QString::number(size));
					accept->click();
					rejected_invalid_scale = form->isVisible() && !table->getColumn(name);
				}
				scale->selectAll();
				QTest::keyClick(scale, Qt::Key_Backspace);
				if(decimals > 0)
					QTest::keyClicks(scale, QString::number(decimals));
			}
			if(name == "exchangeRate")
			{
				auto *tabs = form->findChild<QTabWidget *>();
				QVERIFY(tabs);
				tabs->setCurrentIndex(1);
				auto *positive = form->findChild<QCheckBox *>("mdm_field_check_positive");
				auto *email = form->findChild<QCheckBox *>("mdm_field_check_email");
				QVERIFY(positive && positive->isVisible());
				QVERIFY(email && !email->isVisible());
				positive->setChecked(true);
			}
			configured = true;
			accept->click();
		});
		widget.showObjectForm(ObjectType::Column, nullptr, table);
		QVERIFY(configured);
		QCOMPARE(rejected_invalid_scale, type_name == "numeric" && size > 0);
		QVERIFY(table->getColumn(name));
	};
	add_column("itemCode", "varchar", 42, 0);
	add_column("notes", "varchar", 0, 0);
	add_column("exchangeRate", "numeric", 12, 4);
	QVERIFY(table->getConstraint("exchangeRate_positive_sc"));
	QCOMPARE(table->getConstraint("exchangeRate_positive_sc")->getExpression(), QString("\"exchangeRate\" > 0"));
	add_column("wholeAmount", "numeric", 8, 0);
	add_column("unrestricted", "numeric", 0, 0);
	add_column("createdTime", "time", 0, 0);
	add_column("paidDati", "timestamptz", 0, 0);
	OperationListWidget history;
	history.setModel(&widget);
	const auto before_undo = widget.mdmEditRevision();
	history.undoOperation();
	QVERIFY(!table->getColumn("paidDati"));
	QVERIFY(widget.mdmEditRevision() > before_undo);
	const auto before_redo = widget.mdmEditRevision();
	history.redoOperation();
	QVERIFY(table->getColumn("paidDati"));
	QVERIFY(widget.mdmEditRevision() > before_redo);
	const auto check_types = [](Table *invoice) {
		QVERIFY(invoice);
		const std::pair<QString, PgSqlType> expected[] {
			{"itemCode", PgSqlType::parseString("varchar(42)")},
			{"notes", PgSqlType("varchar")},
			{"exchangeRate", PgSqlType::parseString("numeric(12,4)")},
			{"wholeAmount", PgSqlType::parseString("numeric(8,0)")},
			{"unrestricted", PgSqlType("numeric")},
			{"createdTime", PgSqlType("time")},
			{"paidDati", PgSqlType("timestamptz")}
		};
		for(const auto &[name, type] : expected)
		{
			auto *column = invoice->getColumn(name);
			QVERIFY(column);
			QVERIFY2(column->getType().isExactTo(type), qPrintable(name));
		}
	};
	check_types(table);
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto file = directory.filePath("columnParameters.dbm");
	widget.saveModel(file);
	verifyUpstreamMdmExport(file, false);
	ModelWidget restored;
	restored.getDatabaseModel()->createSystemObjects(false);
	const auto previous_session = restored.mdmEditSessionId();
	restored.loadModel(file);
	QVERIFY(restored.mdmEditSessionId() != previous_session);
	check_types(restored.getDatabaseModel()->getTable("public.invoice"));
	QVERIFY(restored.getDatabaseModel()->getTable("public.invoice")->getConstraint("exchangeRate_positive_sc"));
}
catch(Exception &error)
{
	QFAIL(qPrintable(error.getExceptionsText()));
}

void ModelWidgetTest::keepsMdmCliColumnsInMemoryUntilExplicitSave() try
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("model.changes.dbm");

	struct TestWindow : MainWindow
	{
		using MainWindow::saveAllModels;
		using MainWindow::saveTemporaryModels;
	} window;
	window.initMainWindow();
	window.show();
	window.activateWindow();
	QTRY_VERIFY(window.isActiveWindow());

	auto diagram = std::make_unique<ModelWidget>();
	auto *model = diagram->getDatabaseModel();
	model->createSystemObjects(true);
	const auto make_table = [&](const QString &name, const QString &key_name) {
		auto table = std::make_unique<Table>();
		table->setName(name);
		table->setSchema(model->getSchema("public"));
		auto *key = new Column;
		key->setName(key_name);
		key->setType(PgSqlType("bigint"));
		key->setNotNull(true);
		table->addColumn(key);
		auto *pk = new Constraint;
		pk->setName(key_name);
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(key, Constraint::SourceCols);
		table->addConstraint(pk);
		model->addTable(table.get());
		return table.release();
	};

	auto *gui_table = make_table("invoice", "inv_");
	auto *cli_table = make_table("receipt", "rec_");
	auto *widget = diagram.release();
	window.addModel(widget);
	widget->saveModel(filename, false);
	const auto saved_before = UtilsNs::loadFile(filename);

	QTimer::singleShot(0, widget, [] {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form)
			return;
		const auto reject = qScopeGuard([&]() { if(form->result() != QDialog::Accepted) form->reject(); });
		QCOMPARE(form->objectName(), QString("mdm_column_form"));
		form->findChild<QLineEdit *>("mdm_column_name")->setText("itemCode");
		form->findChild<QLineEdit *>("mdm_column_length")->setText("42");
		form->findChild<QCheckBox *>("mdm_column_optional")->setChecked(false);
		form->findChild<QPlainTextEdit *>("mdm_column_description")->setPlainText("Item code");
		form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
	});
	widget->showObjectForm(ObjectType::Column, nullptr, gui_table);
	auto *gui_column = gui_table->getColumn("itemCode");
	QVERIFY(gui_column);

	const auto error = widget->addMdmColumn(cli_table,
		{"itemCode", PgSqlType::parseString("varchar(42)"), true, "Item code", {}});
	QVERIFY2(error.isEmpty(), qPrintable(error));
	auto *cli_column = cli_table->getColumn("itemCode");
	QVERIFY(cli_column);
	QVERIFY(cli_column->getType().isExactTo(gui_column->getType()));
	QCOMPARE(cli_column->isNotNull(), gui_column->isNotNull());
	QCOMPARE(cli_column->getDiagramDescription(), gui_column->getDiagramDescription());

	QVERIFY(widget->requiresExplicitSave());
	model->setInvalidated(false);
	window.activateWindow();
	QTRY_VERIFY(window.isActiveWindow());
	window.saveAllModels(true);
	window.saveTemporaryModels();
	QCOMPARE(UtilsNs::loadFile(filename), saved_before);
	QVERIFY(!QFile::exists(widget->getTempFilename()));
	QVERIFY(widget->isModified());
	QVERIFY(widget->requiresExplicitSave());

	window.saveAllModels();
	QVERIFY(UtilsNs::loadFile(filename).contains("itemCode"));
	QVERIFY(!widget->isModified());
	QVERIFY(!widget->requiresExplicitSave());

	gui_column->setDiagramDescription("Regular GUI edit");
	widget->setModified(true);
	model->setInvalidated(false);
	window.activateWindow();
	QTRY_VERIFY(window.isActiveWindow());
	window.saveAllModels(true);
	QVERIFY(!widget->isModified());
}
catch(Exception &error)
{
	QFAIL(qPrintable(error.getExceptionsText()));
}

void ModelWidgetTest::createsAndPersistsDefaultRoot() try
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	widget.show();
	auto *new_module = widget.findChild<QAction *>("mdm_new_module");
	QVERIFY(new_module);
	const auto create_module = [&](const QString &name, const QString &mnemonic, const QString &schema, bool namespace_only,
								   const std::optional<QString> &path = {}) {
		bool configured = false;
		QString error;
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form || form->objectName() != "mdm_module_form")
				return;
			form->findChild<QLineEdit *>("mdm_module_name")->setText(name);
			form->findChild<QLineEdit *>("mdm_module_mnemonic")->setText(mnemonic);
			if(namespace_only)
				form->findChild<QButtonGroup *>("mdm_module_purpose")->button(static_cast<int>(Mdm::TableKind::Namespace))->setChecked(true);
			auto *schemas = form->findChild<QComboBox *>("mdm_schema");
			auto *paths = form->findChild<QComboBox *>("mdm_module_parent");
			const int schema_index = schemas->findData(schema);
			if(schema_index >= 0)
				schemas->setCurrentIndex(schema_index);
			const int path_index = path ? paths->findData(*path) : paths->currentIndex();
			if(schema_index < 0 || path_index < 0)
			{
				form->reject();
				return;
			}
			paths->setCurrentIndex(path_index);
			form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
			configured = form->result() == QDialog::Accepted;
			if(!configured)
			{
				error = form->findChild<QLabel *>("mdm_form_error")->text();
				form->reject();
			}
		});
		new_module->trigger();
		QVERIFY2(configured, qPrintable(error));
	};
	const auto configure = [&](const std::vector<std::pair<QString, QString>> &settings) {
		const auto existing = Mdm::defaultRoots(model);
		std::vector<Mdm::RootSetting> roots;
		for(size_t row = 0; row < settings.size(); ++row)
		{
			const auto previous = row < existing.size() ? Mdm::describe(existing[row])->mnemonic : QString();
			roots.push_back({previous, settings[row].first, settings[row].second});
		}
		const auto error = Mdm::configureDefaultRoots(model, widget.getOperationList(), model->getSchema("public"), roots);
		QVERIFY2(error.isEmpty(), qPrintable(error));
	};
	create_module("customer", "cus", "public", false);
	create_module("catalog", "cat", "public", true);
	create_module("product", "prd", "public", false, "cat");
	create_module("account", "acc", "public", true, "cus");
	auto *customer = model->getTable("public.customer");
	auto *product = model->getTable("public.cat_product");
	QVERIFY(customer && product);
	auto *reference_column = new Column;
	reference_column->setName("cus_customer");
	reference_column->setType(PgSqlType("bigint"));
	product->addColumn(reference_column);
	auto *reference = new Constraint;
	reference->setName("catprd_cus_customer");
	reference->setConstraintType(ConstraintType::ForeignKey);
	reference->setReferencedTable(customer);
	reference->addColumn(reference_column, Constraint::SourceCols);
	reference->addColumn(customer->getPrimaryKey()->getColumn(0, Constraint::SourceCols), Constraint::ReferencedCols);
	product->addConstraint(reference);
	auto *reference_index = new Index;
	reference_index->setName(Mdm::foreignKeyIndexName(reference->getName()));
	reference_index->setIndexingType(IndexingType(IndexingType::Btree));
	reference_index->addIndexElement(reference_column, nullptr, nullptr, false, true, false);
	product->addIndex(reference_index);
	model->updateTableFKRelationships(product);

	configure({{"application", "app"}});
	auto *root = Mdm::defaultRoot(model);
	QVERIFY(root);
	QCOMPARE(root->getName(), QStringLiteral("application_m"));
	QVERIFY(!dynamic_cast<TableView *>(root->getOverlyingObject())->isVisible());
	QCOMPARE(customer->getName(), QStringLiteral("app_customer"));
	QCOMPARE(customer->getPrimaryKey()->getName(), QStringLiteral("appcus_"));
	QVERIFY(model->getTable("public.appcus_account_m"));
	QVERIFY(model->getTable("public.cat_product"));
	QVERIFY(model->getTable("public.catalog_m"));
	QCOMPARE(model->getObjectCount(ObjectType::BaseRelationship), 1u);
	QCOMPARE(reference->getName(), QStringLiteral("catprd_appcus_customer"));
	QVERIFY(product->getIndex("catprd_appcus_customer_f"));
	QVERIFY(reference->getReferencedTable() == customer);

	auto *operations = widget.getOperationList();
	operations->undoOperation();
	QVERIFY(!Mdm::defaultRoot(model));
	QVERIFY(model->getTable("public.cus_account_m"));
	QCOMPARE(reference_column->getName(), QStringLiteral("cus_customer"));
	operations->redoOperation();
	QVERIFY(Mdm::defaultRoot(model));
	QVERIFY(model->getTable("public.appcus_account_m"));

	create_module("history", "his", "public", false);
	QVERIFY(model->getTable("public.app_history"));
	create_module("labels", "lbl", "public", true);
	QVERIFY(model->getTable("public.labels_m"));
	auto *schema = new Schema;
	schema->setName("billing");
	model->addSchema(schema);
	create_module("invoice", "inv", "billing", false);
	QVERIFY(Mdm::defaultRoot(model, schema));
	QVERIFY(model->getTable("billing.app_invoice"));
	configure({{"application", "app"}, {"billingRoot", "blg"}});
	QCOMPARE(Mdm::defaultRoots(model).size(), size_t(2));
	QCOMPARE(customer->getName(), QStringLiteral("app_customer"));
	create_module("vendor", "vnd", "public", false, QStringLiteral("blg"));
	QVERIFY(model->getTable("public.blg_vendor"));
	create_module("receipt", "rct", "billing", false);
	QVERIFY(model->getTable("billing.blg_receipt"));
	QVERIFY(Mdm::defaultRoot(model, schema, "blg"));
	QCOMPARE(Mdm::lastRootMnemonic(model), QStringLiteral("blg"));

	const auto edit_customer_root = [&](const QString &previous, const QString &selected) {
		auto *customer_view = static_cast<TableView *>(customer->getOverlyingObject());
		customer_view->setPos(1000, 750);
		auto *viewport = widget.getViewport();
		viewport->setSceneRect(viewport->sceneRect().united(customer_view->sceneBoundingRect().adjusted(-200, -200, 200, 200)));
		viewport->centerOn(customer_view);
		QCoreApplication::processEvents();
		const auto header = customer_view->sceneBoundingRect().topLeft();
		QPoint name_pos;
		for(int y = 2; y < 28 && name_pos.isNull(); ++y)
			if(customer_view->moduleNameAt(header + QPointF(14, y)))
				name_pos = viewport->mapFromScene(header + QPointF(14, y));
		QVERIFY(!name_pos.isNull() && viewport->viewport()->rect().contains(name_pos));
		bool root_edited = false;
		QTimer poll;
		QObject::connect(&poll, &QTimer::timeout, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form)
				return;
			poll.stop();
			const auto close_on_failure = qScopeGuard([&]() { if(form->result() != QDialog::Accepted) form->reject(); });
			auto *roots = form->findChild<QComboBox *>("mdm_identity_root");
			QVERIFY(roots);
			QCOMPARE(roots->currentData().toString(), previous);
			const auto index = roots->findData(selected);
			QVERIFY(index >= 0);
			roots->setCurrentIndex(index);
			form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
			root_edited = form->result() == QDialog::Accepted;
		});
		poll.start(10);
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, name_pos);
		QTRY_VERIFY(root_edited);
	};
	edit_customer_root("app", "blg");
	QCOMPARE(model->getTable("public.blg_customer"), customer);
	QVERIFY(model->getTable("public.blgcus_account_m"));
	QCOMPARE(reference->getName(), QStringLiteral("catprd_blgcus_customer"));
	operations->undoOperation();
	QCOMPARE(model->getTable("public.app_customer"), customer);
	QVERIFY(model->getTable("public.appcus_account_m"));
	operations->redoOperation();
	QCOMPARE(model->getTable("public.blg_customer"), customer);
	operations->undoOperation();

	auto *relation = model->getRelationship(product, customer, reference);
	QVERIFY(relation);
	const auto previous_xml = relation->getSourceCode(SchemaParser::XmlCode);
	QVERIFY(previous_xml.contains(QStringLiteral("dst-table=\"public.app_customer\"")));
	QVERIFY(previous_xml.contains(QStringLiteral("reference-fk=\"catprd_appcus_customer\"")));
	configure({{"suite", "ste"}, {"billingRoot", "blg"}});
	QCOMPARE(Mdm::defaultRoot(model, schema)->getName(), QStringLiteral("suite_m"));
	QCOMPARE(customer->getName(), QStringLiteral("ste_customer"));
	QVERIFY(model->getTable("billing.ste_invoice"));
	QVERIFY(product->getIndex("catprd_stecus_customer_f"));
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto file = directory.filePath("default-root.dbm");
	widget.saveModel(file);
	const auto saved_xml = UtilsNs::loadFile(file);
	QVERIFY(saved_xml.contains("dst-table=\"public.ste_customer\""));
	QVERIFY(saved_xml.contains("reference-fk=\"catprd_stecus_customer\""));
	verifyUpstreamMdmExport(file, true);
	ModelWidget loaded;
	loaded.getDatabaseModel()->createSystemObjects(false);
	loaded.loadModel(file);
	auto *loaded_root = Mdm::defaultRoot(loaded.getDatabaseModel());
	QVERIFY(loaded_root);
	QCOMPARE(Mdm::describe(loaded_root)->mnemonic, QStringLiteral("ste"));
	QVERIFY(!dynamic_cast<TableView *>(loaded_root->getOverlyingObject())->isVisible());
	QVERIFY(loaded.getDatabaseModel()->getTable("billing.ste_invoice"));
	QVERIFY(loaded.getDatabaseModel()->getTable("billing.blg_receipt"));
	QCOMPARE(Mdm::defaultRoots(loaded.getDatabaseModel()).size(), size_t(2));
	QCOMPARE(Mdm::lastRootMnemonic(loaded.getDatabaseModel()), QStringLiteral("blg"));
	bool root_preselected = false;
	QTimer::singleShot(0, &loaded, [&]() {
		if(auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
		{
			const auto *paths = form->findChild<QComboBox *>("mdm_module_parent");
			root_preselected = paths && paths->currentData().toString() == "blg";
			form->reject();
		}
	});
	loaded.findChild<QAction *>("mdm_new_module")->trigger();
	QVERIFY(root_preselected);

	configure({});
	QVERIFY(!Mdm::defaultRoot(model));
	QVERIFY(model->getTable("public.cus_account_m"));
	QVERIFY(model->getTable("billing.invoice"));
	QVERIFY(model->getTable("billing.receipt"));
	operations->undoOperation();
	QVERIFY(Mdm::defaultRoot(model, schema));
	QVERIFY(model->getTable("billing.ste_invoice"));
	QVERIFY(model->getTable("billing.blg_receipt"));

	edit_customer_root("ste", QStringLiteral(""));
	QCOMPARE(model->getTable("public.customer"), customer);
	QVERIFY(model->getTable("public.cus_account_m"));
	QVERIFY(product->getIndex("catprd_cus_customer_f"));
	QCOMPARE(customer->getPrimaryKey()->getName(), QStringLiteral("cus_"));
	operations->undoOperation();
	QCOMPARE(model->getTable("public.ste_customer"), customer);
	QVERIFY(product->getIndex("catprd_stecus_customer_f"));
	operations->redoOperation();
	QCOMPARE(model->getTable("public.customer"), customer);

	create_module("division", "div", "public", false, QStringLiteral(""));
	QVERIFY(model->getTable("public.division"));
	QVERIFY(Mdm::lastRootMnemonic(model).isEmpty() && !Mdm::lastRootMnemonic(model).isNull());
	create_module("region", "reg", "public", false);
	auto *region = model->getTable("public.region");
	QVERIFY(region);
	QCOMPARE(region->getPrimaryKey()->getName(), QStringLiteral("reg_"));
	const auto rootless_file = directory.filePath("empty-root.dbm");
	widget.saveModel(rootless_file);
	verifyUpstreamMdmExport(rootless_file, true);
	ModelWidget reloaded;
	reloaded.getDatabaseModel()->createSystemObjects(false);
	reloaded.loadModel(rootless_file);
	QVERIFY(reloaded.getDatabaseModel()->getTable("public.region"));
	QVERIFY(reloaded.getDatabaseModel()->getTable("public.cus_account_m"));
	QCOMPARE(Mdm::defaultRoots(reloaded.getDatabaseModel()).size(), size_t(2));
	QVERIFY(Mdm::lastRootMnemonic(reloaded.getDatabaseModel()).isEmpty() &&
			!Mdm::lastRootMnemonic(reloaded.getDatabaseModel()).isNull());
	bool empty_root_preselected = false;
	QTimer::singleShot(0, &reloaded, [&]() {
		if(auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
		{
			const auto *paths = form->findChild<QComboBox *>("mdm_module_parent");
			empty_root_preselected = paths && paths->currentIndex() >= 0 && paths->currentData().toString().isEmpty();
			form->reject();
		}
	});
	reloaded.findChild<QAction *>("mdm_new_module")->trigger();
	QVERIFY(empty_root_preselected);
}
catch(Exception &error)
{
	QFAIL(qPrintable(error.getExceptionsText()));
}

void ModelWidgetTest::showsAndEditsMdmConstraints() try
{
	const bool saved_placeholders = BaseObjectView::isPlaceholderEnabled();
	const auto restore_placeholders = qScopeGuard([&]() { BaseObjectView::setPlaceholderEnabled(saved_placeholders); });
	BaseObjectView::setPlaceholderEnabled(false);

	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	auto *operations = widget.getOperationList();
	model->createSystemObjects(true);
	auto *schema = model->getObject("public", ObjectType::Schema);
	const auto column = [](Table *table, const QString &name, const QString &type) {
		auto *field = new Column;
		field->setName(name);
		field->setType(PgSqlType::parseString(type));
		table->addColumn(field);
		return field;
	};
	const auto module = [&](const QString &name, const QString &key_name, const QPointF &position) {
		auto *table = new Table;
		table->setSchema(schema);
		table->setName(name);
		table->setPosition(position);
		auto *pk = new Constraint;
		pk->setName(key_name);
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(column(table, key_name, "integer"), Constraint::SourceCols);
		table->addConstraint(pk);
		model->addTable(table);
		return table;
	};
	auto *range_overlap = new Function;
	range_overlap->setSchema(schema);
	range_overlap->setName("booking_range_overlap");
	range_overlap->setLanguage(model->getObject("sql", ObjectType::Language));
	range_overlap->setReturnType(PgSqlType("boolean"));
	range_overlap->addParameter(Parameter("lhs", PgSqlType("int4range")));
	range_overlap->addParameter(Parameter("rhs", PgSqlType("int4range")));
	range_overlap->setFunctionSource("SELECT lhs && rhs");
	range_overlap->setSQLDisabled(true);
	model->addFunction(range_overlap);
	auto *overlap = new Operator;
	overlap->setSchema(schema);
	overlap->setName("&&&");
	overlap->setArgumentType(PgSqlType("int4range"), Operator::LeftArg);
	overlap->setArgumentType(PgSqlType("int4range"), Operator::RightArg);
	overlap->setFunction(range_overlap, Operator::FuncOperator);
	overlap->setSQLDisabled(true);
	model->addOperator(overlap);

	auto *booking = module("booking", "bkg_", {100, 100});
	auto *zone = module("zone", "zon_", {630, 165});
	auto *zone_name = column(zone, "zoneName", "text");
	auto *amount = column(booking, "amount", "integer");
	auto *start = column(booking, "startDati", "timestamptz");
	auto *label = column(booking, "label", "text");
	auto *period = column(booking, "period", "int4range");
	auto *season = column(booking, "seasonCode", "integer");
	auto *lower = column(booking, "lower", "integer");
	auto *unused = column(booking, "unused", "integer");
	auto *numeric = column(booking, "numeric", "integer");
	auto *zone_id = column(booking, "zon_", "integer");
	auto *fk = new Constraint;
	fk->setName("bkg_zon_");
	fk->setConstraintType(ConstraintType::ForeignKey);
	fk->setReferencedTable(zone);
	fk->addColumn(zone_id, Constraint::SourceCols);
	fk->addColumn(zone->getPrimaryKey()->getColumn(0, Constraint::SourceCols), Constraint::ReferencedCols);
	booking->addConstraint(fk);
	auto *check = new Constraint;
	check->setName("bkg_amount_c");
	check->setConstraintType(ConstraintType::Check);
	check->setExpression("amount::numeric > 0 AND lower(label) <> 'unused' AND label <> $$unused$$ "
						 "AND \"startDati\" IS NOT NULL AND zon_ IS NOT NULL /* lower, unused */");
	booking->addConstraint(check);
	auto *amount_index = new Index;
	amount_index->setName("bkg_amount_i");
	amount_index->setIndexingType(IndexingType(IndexingType::Btree));
	amount_index->addIndexElement(amount, nullptr, nullptr, false, true, false);
	booking->addIndex(amount_index);

	auto *exclude = new Constraint;
	exclude->setName("bkg_period_x");
	exclude->setConstraintType(ConstraintType::Exclude);
	exclude->setIndexType(IndexingType::Gist);
	ExcludeElement direct, expression;
	direct.setColumn(period);
	direct.setOperator(overlap);
	expression.setExpression("int4range(amount, amount + 1)");
	expression.setOperator(overlap);
	exclude->addExcludeElement(direct);
	exclude->addExcludeElement(expression);
	exclude->setExpression("coalesce(\"seasonCode\", 0) > 0");
	booking->addConstraint(exclude);
	booking->setModified(true);
	zone->setModified(true);
	model->updateTableFKRelationships(booking);

	const auto definitions = Mdm::diagramConstraints(booking);
	QCOMPARE(definitions.size(), size_t(2));
	QCOMPARE(definitions.at(0).constraint, check);
	QCOMPARE(definitions.at(0).columns, (QSet<Column *>{amount, label, start, zone_id}));
	QCOMPARE(definitions.at(1).constraint, exclude);
	QCOMPARE(definitions.at(1).columns, (QSet<Column *>{amount, period, season}));
	QVERIFY(!definitions.at(0).columns.contains(lower) && !definitions.at(0).columns.contains(unused) &&
			!definitions.at(0).columns.contains(numeric));

	widget.resize(1100, 770);
	widget.show();
	auto *scene = widget.getScene();
	auto *viewport = widget.getViewport();
	scene->setSceneRect(QRectF(0, 0, 1000, 800));
	viewport->centerOn(405, 300);
	QCoreApplication::processEvents();
	auto *view = static_cast<TableView *>(booking->getOverlyingObject());
	for(auto *item : scene->items())
		if(auto *row = dynamic_cast<TableObjectView *>(item))
			QVERIFY(row->getUnderlyingObject() != amount_index);
	auto *relationship = model->getRelationship(booking, zone, fk);
	QVERIFY(relationship && relationship->getOverlyingObject());
	const auto find_badge = [&](Constraint *constraint, const QRectF &region, const QRectF &excluded = {}) -> std::optional<QPoint> {
		for(double y = region.top(); y <= region.bottom(); y += 2)
			for(double x = region.left(); x <= region.right(); x += 2)
			{
				const auto point = viewport->mapFromScene(QPointF(x, y));
				const auto scene_position = viewport->mapToScene(point);
				if(viewport->viewport()->rect().contains(point) && !excluded.contains(scene_position) &&
						scene->mdmConstraintAt(scene_position) == constraint)
					return point;
			}
		return {};
	};
	const auto field_rect = [&]() {
		for(auto *item : scene->items())
			if(auto *row = dynamic_cast<TableObjectView *>(item); row && row->getUnderlyingObject() == amount)
				return row->sceneBoundingRect();
		return QRectF();
	};
	const auto numbers = view->constraintNumbers({amount});
	QCOMPARE(numbers.size(), size_t(2));
	QCOMPARE(numbers[0].second, 1);
	QCOMPARE(numbers[1].second, 2);
	const auto row = field_rect();
	QVERIFY(!row.isEmpty());
	const auto badge_region = QRectF(row.left(), row.top(), view->sceneBoundingRect().right() - row.left(), row.height());
	const auto first = find_badge(check, badge_region);
	const auto second = find_badge(exclude, badge_region);
	QVERIFY(first && second && first->x() < second->x());
	const auto *line = static_cast<RelationshipView *>(relationship->getOverlyingObject());
	const auto endpoint = line->getMdmOptionalityPoint();
	QVERIFY(endpoint);
	const auto fk_badge = find_badge(check, QRectF(*endpoint - QPointF(42, 42), QSizeF(84, 84)), view->sceneBoundingRect());
	QVERIFY(fk_badge);
	QMouseEvent hover(QEvent::MouseMove, *fk_badge, viewport->viewport()->mapToGlobal(*fk_badge),
					  Qt::NoButton, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(viewport->viewport(), &hover);
	QCOMPARE(scene->mdmHoveredConstraint(), check);
	QGraphicsSceneHelpEvent help(QEvent::GraphicsSceneHelp);
	help.setWidget(viewport->viewport());
	help.setScenePos(viewport->mapToScene(*fk_badge));
	help.setScreenPos(viewport->viewport()->mapToGlobal(*fk_badge));
	QApplication::sendEvent(scene, &help);
	QVERIFY(QToolTip::text().contains("bkg_amount_c") && QToolTip::text().contains("CHECK") &&
			QToolTip::text().contains("amount::numeric"));
	QToolTip::hideText();

	for(auto *item : scene->items())
		if(auto *text = dynamic_cast<QGraphicsSimpleTextItem *>(item); text && text->topLevelItem() == view)
			QVERIFY(!text->text().endsWith("Constraints"));
	const auto constraint_row = [&](Constraint *constraint) {
		const auto bounds = view->sceneBoundingRect();
		const QRectF left_margin(bounds.left() + 2, row.bottom(), 20, bounds.bottom() - row.bottom());
		return find_badge(constraint, left_margin);
	};
	QVERIFY(constraint_row(exclude));
	QGraphicsPathItem *frame = nullptr;
	for(auto *item : scene->items())
		if(auto *path = dynamic_cast<QGraphicsPathItem *>(item); path && path->topLevelItem() == view)
			frame = path;
	QVERIFY(frame);
	const auto panel = frame->parentItem()->boundingRect();
	QCOMPARE(frame->path().boundingRect(), panel);
	QPainterPathStroker border_stroker(frame->pen());
	const auto border = border_stroker.createStroke(frame->path());
	QVERIFY(border.contains({panel.left(), panel.center().y()}));
	QVERIFY(border.contains({panel.right(), panel.center().y()}));
	QVERIFY(border.contains({panel.center().x(), panel.top()}));
	QVERIFY(!border.contains({panel.center().x(), panel.bottom()}));
	const auto check_row = constraint_row(check);
	QVERIFY(check_row);
	const auto field = viewport->mapFromScene(QPointF(row.left() + 4, row.center().y()));
	const auto check_context = [&](const QPoint &at, BaseObject *expected, qsizetype selected_count) {
		bool opened = false;
		QTimer poll;
		QObject::connect(&poll, &QTimer::timeout, &widget, [&]() {
			auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
			if(!menu)
				return;
			const auto close = qScopeGuard([&]() { menu->close(); });
			QCOMPARE(widget.getSelectedObjects(), (std::vector<BaseObject *>{expected}));
			QCOMPARE(scene->selectedItems().size(), selected_count);
			QVERIFY(!view->isSelected());
			opened = true;
		});
		poll.start(10);
		QTest::mouseClick(viewport->viewport(), Qt::RightButton, Qt::NoModifier, at);
		QTRY_VERIFY_WITH_TIMEOUT(opened, 3000);
		QCOMPARE(scene->selectedItems().size(), selected_count);
	};
	check_context(field, amount, 0);
	check_context(*check_row, check, 0);
	QVERIFY(widget.getSelectedObjects().empty());
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, field);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, *check_row);
	const std::vector<BaseObject *> selection {amount, check};
	QCOMPARE(widget.getSelectedObjects(), selection);
	check_context(field, amount, 2);
	check_context(*check_row, check, 2);
	QCOMPARE(widget.getSelectedObjects(), selection);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, *first);
	QCOMPARE(widget.getSelectedObjects(), (std::vector<BaseObject *>{amount}));
	TableObjectView *zone_row = nullptr;
	for(auto *item : scene->items())
		if(auto *value = dynamic_cast<TableObjectView *>(item); value && value->getUnderlyingObject() == zone_name)
			zone_row = value;
	QVERIFY(zone_row);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier,
					  viewport->mapFromScene(zone_row->sceneBoundingRect().center()));
	QCOMPARE(widget.getSelectedObjects(), (std::vector<BaseObject *>{amount, zone_name}));
	scene->clearSelection();
	QVERIFY(widget.getSelectedObjects().empty());

	auto *zone_view = static_cast<TableView *>(zone->getOverlyingObject());
	const auto zone_position = zone_view->pos();
	const auto zone_z = zone_view->zValue();
	const auto covered_point = viewport->mapToScene(*check_row);
	zone_view->setZValue(view->zValue() + 10);
	zone_view->setPos(covered_point - QPointF(20, 10));
	QVERIFY(zone_view->sceneBoundingRect().contains(covered_point));
	QVERIFY(!scene->mdmConstraintAt(covered_point));
	zone_view->setPos(zone_position);
	zone_view->setZValue(zone_z);

	const auto prior_position = view->pos();
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, *check_row);
	QTest::mouseMove(viewport->viewport(), *check_row + QPoint(40, 30), 20);
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, *check_row + QPoint(40, 30));
	QVERIFY(view->pos() != prior_position);
	operations->undoOperation();
	QCOMPARE(view->pos(), prior_position);

	bool edited = false;
	QTimer edit_poll;
	connect(&edit_poll, &QTimer::timeout, &widget, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form)
			return;
		edit_poll.stop();
		const auto close = qScopeGuard([&]() { if(form->result() != QDialog::Accepted) form->QDialog::reject(); });
		auto *name = form->findChild<QLineEdit *>("name_edt");
		auto *expr = form->findChild<QPlainTextEdit *>("expression_txt");
		QVERIFY(name && expr);
		QCOMPARE(name->text(), check->getName());
		name->setText("bkg_z_c");
		expr->setPlainText("amount > 0");
		form->findChild<QPushButton *>("accept_btn")->click();
		edited = form->result() == QDialog::Accepted;
	});
	edit_poll.start(10);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, *first);
	QTRY_VERIFY(edited);
	QCOMPARE(view->constraintNumbers({amount}).front().first, exclude);
	QVERIFY(view->constraintNumbers({zone_id}).empty());
	operations->undoOperation();
	QCOMPARE(view->constraintNumbers({amount}).front().first, check);
	operations->redoOperation();
	QCOMPARE(view->constraintNumbers({amount}).front().first, exclude);

	const auto exclusion_row = constraint_row(exclude);
	QVERIFY(exclusion_row);
	bool deleted = false;
	QTimer delete_poll;
	connect(&delete_poll, &QTimer::timeout, &widget, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form)
			return;
		delete_poll.stop();
		const auto close = qScopeGuard([&]() { if(form->result() != QDialog::Accepted) form->QDialog::reject(); });
		auto *button = form->findChild<QPushButton *>("mdm_delete_constraint");
		QVERIFY(button && button->isVisible() && button->isEnabled());
		QTimer::singleShot(0, form, [form]() {
			if(auto *confirmation = qobject_cast<QDialog *>(QApplication::activeModalWidget()); confirmation && confirmation != form)
				confirmation->reject();
		});
		button->click();
		QCOMPARE(booking->getConstraint(exclude->getName()), exclude);
		QTimer::singleShot(0, form, [form]() {
			if(auto *confirmation = qobject_cast<QDialog *>(QApplication::activeModalWidget()); confirmation && confirmation != form)
				confirmation->accept();
		});
		button->click();
		deleted = form->result() == QDialog::Accepted;
	});
	delete_poll.start(10);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, *exclusion_row);
	QTRY_VERIFY(deleted);
	QCOMPARE(view->diagramConstraintCount(), 1);
	QVERIFY(!booking->getConstraint(exclude->getName()));
	operations->undoOperation();
	QCOMPARE(view->diagramConstraintCount(), 2);
	QCOMPARE(booking->getConstraint(exclude->getName()), exclude);
	operations->redoOperation();
	QCOMPARE(view->diagramConstraintCount(), 1);
	operations->undoOperation();

	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto path = directory.filePath("constraints.dbm");
	const auto sql = model->getSourceCode(SchemaParser::SqlCode);
	QVERIFY(sql.contains("EXCLUDE") && sql.contains("WHERE") && sql.contains("coalesce(\"seasonCode\", 0) > 0"));
	widget.saveModel(path);
	verifyUpstreamMdmExport(path, true);
	ModelWidget loaded;
	loaded.getDatabaseModel()->createSystemObjects(false);
	loaded.loadModel(path);
	auto *saved = loaded.getDatabaseModel()->getTable("public.booking");
	QVERIFY(saved);
	const auto restored = Mdm::diagramConstraints(saved);
	QCOMPARE(restored.size(), size_t(2));
	QVERIFY(std::any_of(restored.cbegin(), restored.cend(), [saved](const auto &entry) {
		return entry.constraint->getConstraintType() == ConstraintType::Exclude &&
			   entry.columns.contains(saved->getColumn("seasonCode"));
	}));

	auto layout = booking->getDiagramLayout();
	layout.table_size = view->boundingRect().size() + QSizeF(0, 100);
	booking->setDiagramLayout(layout);
	booking->setModified(true);
	const auto table_size = view->boundingRect().size();
	const auto fk_endpoint = line->getMdmOptionalityPoint();
	QVERIFY(fk_endpoint);
	const QRectF fk_region(*fk_endpoint - QPointF(64, 64), QSizeF(128, 128));
	const auto relationship_badge = [&](Constraint *constraint) {
		return find_badge(constraint, fk_region, view->sceneBoundingRect());
	};
	const auto add_constraint = [&](Constraint *constraint) {
		booking->addConstraint(constraint);
		operations->registerObject(constraint, Operation::ObjCreated, -1, booking);
		booking->setModified(true);
	};
	auto *unique = new Constraint;
	unique->setName("bkg_zone_u");
	unique->setConstraintType(ConstraintType::Unique);
	unique->addColumn(zone_id, Constraint::SourceCols);
	add_constraint(unique);
	QCOMPARE(view->boundingRect().size(), table_size);
	const auto first_slot = relationship_badge(unique);
	QVERIFY(first_slot);

	auto *fk_check = new Constraint;
	fk_check->setName("bkg_zonePresent_c");
	fk_check->setConstraintType(ConstraintType::Check);
	fk_check->setExpression("zon_ IS NOT NULL");
	add_constraint(fk_check);
	QCOMPARE(view->boundingRect().size(), table_size);
	QCOMPARE(relationship_badge(fk_check), first_slot);
	const auto second_slot = relationship_badge(unique);
	QVERIFY(second_slot && second_slot != first_slot);

	operations->registerObject(fk_check, Operation::ObjRemoved, booking->getObjectIndex(fk_check), booking);
	booking->removeObject(fk_check);
	booking->setModified(true);
	QCOMPARE(view->boundingRect().size(), table_size);
	QCOMPARE(relationship_badge(unique), first_slot);
	QVERIFY(!relationship_badge(fk_check));
	operations->undoOperation();
	QCOMPARE(relationship_badge(fk_check), first_slot);
	QCOMPARE(relationship_badge(unique), second_slot);
	operations->redoOperation();
	QCOMPARE(relationship_badge(unique), first_slot);
	QVERIFY(!relationship_badge(fk_check));
}
catch(Exception &error)
{
	QFAIL(qPrintable(error.getExceptionsText()));
}

void ModelWidgetTest::createsMdmConstraintsFromSelection()
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	const auto create_table = [&](const QString &name, const QString &key_name, const QPointF &position) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model->getSchema("public"));
		table->setPosition(position);
		auto *key = new Column;
		key->setName(key_name);
		key->setType(PgSqlType("integer"));
		table->addColumn(key);
		auto *pk = new Constraint;
		pk->setName(key_name);
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(key, Constraint::SourceCols);
		table->addConstraint(pk);
		model->addTable(table);
		return table;
	};
	auto *booking = create_table("booking", "bkg_", {60, 120});
	auto *room = create_table("room", "rom_", {540, 145});
	const auto add_column = [booking](const QString &name, const QString &type) {
		auto *column = new Column;
		column->setName(name);
		column->setType(PgSqlType(type));
		booking->addColumn(column);
		return column;
	};
	auto *effective = add_column("effectiveDate", "date");
	auto *expiry = add_column("expiryDate", "date");
	auto *effective_dati = add_column("effectiveDati", "timestamptz");
	effective_dati->setType(PgSqlType::parseString("timestamp with time zone"));
	auto *expiry_dati = add_column("expiryDati", "timestamptz");
	auto *site_key = add_column("siteId", "bigint");
	auto *room_key = add_column("rom_", "integer");
	auto *fk = new Constraint;
	fk->setName("bkg_rom_");
	fk->setConstraintType(ConstraintType::ForeignKey);
	fk->setReferencedTable(room);
	fk->addColumn(room_key, Constraint::SourceCols);
	fk->addColumn(room->getColumn("rom_"), Constraint::ReferencedCols);
	booking->addConstraint(fk);
	model->updateTableFKRelationships(booking);
	booking->setModified(true);

	auto *eq = Mdm::systemOperator(model, "=", PgSqlType("integer"), PgSqlType("integer"));
	auto *overlap = Mdm::systemOperator(model, "&&", PgSqlType("anyrange"), PgSqlType("anyrange"));
	QVERIFY(eq && overlap && eq->isSystemObject() && overlap->isSystemObject());
	QVERIFY(eq->getSourceCode(SchemaParser::SqlCode).isEmpty() && eq->getDropCode(false).isEmpty());
	QVERIFY(Mdm::systemOperator(model, "-|-", PgSqlType("anyrange"), PgSqlType("anyrange")));
	QVERIFY(Mdm::systemOperator(model, "=", PgSqlType("varchar"), PgSqlType("varchar")));
	widget.resize(1060, 740);
	widget.show();
	auto *scene = widget.getScene();
	auto *viewport = widget.getViewport();
	scene->setSceneRect(QRectF(-140, -120, 1100, 750));
	viewport->centerOn(320, 220);
	QCoreApplication::processEvents();
	auto *table_view = static_cast<TableView *>(booking->getOverlyingObject());
	auto *relationship = static_cast<RelationshipView *>(model->getRelationship(booking, room, fk)->getOverlyingObject());
	const auto link = [&]() {
		const auto route = relationship->getDiagramRoute();
		QLineF longest;
		for(size_t idx = 1; idx < route.size(); ++idx)
		{
			const QLineF segment(route[idx - 1], route[idx]);
			if(segment.length() > longest.length())
				longest = segment;
		}
		return viewport->mapFromScene(longest.center());
	};
	QVERIFY(relationship->getDiagramRoute().size() >= 2);
	const auto empty_header = table_view->sceneBoundingRect().topRight() + QPointF(-12, 12);
	QVERIFY(!table_view->moduleNameAt(empty_header));
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, viewport->mapFromScene(empty_header));
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, link());
	QVERIFY(scene->selectedItems().isEmpty());
	const auto column_position = [&](Column *column) -> QPoint {
		for(auto *item : scene->items())
			if(auto *row = dynamic_cast<TableObjectView *>(item); row && row->getUnderlyingObject() == column && row->isVisible())
				return viewport->mapFromScene(row->sceneBoundingRect().center());
		return {};
	};
	const auto select = [&](Column *column) {
		const auto position = column_position(column);
		QVERIFY(!position.isNull());
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, position);
	};
	const auto create = [&](const QString &action_name, const QString &label, const QString &preset_name,
							const QString &expected_name, bool native = false, bool include_fk = true,
							std::pair<Column *, Column *> period = {}, Column *extra_key = nullptr) {
		scene->clearSelection();
		select(period.second ? period.second : expiry);
		select(period.first ? period.first : effective);
		if(include_fk)
			QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, link());
		if(extra_key)
			select(extra_key);
		QCOMPARE(relationship->isSelected(), include_fk);
		QCOMPARE(scene->selectedItems().size(), 2 + int(include_fk) + int(extra_key != nullptr));
		bool handled = false, native_opened = false;
		QTimer poll;
		QObject::connect(&poll, &QTimer::timeout, &widget, [&]() {
			if(auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget()))
			{
				for(auto *item : popup->actions())
					if(item->menu())
						for(auto *action : item->menu()->actions())
							if(action->objectName() == action_name)
							{
								popup->close();
								QTimer::singleShot(0, action, &QAction::trigger);
								return;
							}
				popup->close();
				return;
			}
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form)
				return;
			if(form->objectName() != "mdm_constraint_form")
			{
				const auto close = qScopeGuard([&]() { form->reject(); });
				if(auto *expression = form->findChild<QPlainTextEdit *>("expression_txt"); native && expression)
				{
					QCOMPARE(form->findChild<QLineEdit *>("name_edt")->text(), expected_name);
					if(action_name == "mdm_new_check")
						QCOMPARE(expression->toPlainText(), QStringLiteral("\"expiryDate\", \"effectiveDate\", rom_"));
					else
					{
						bool elements = false;
						for(auto *table : form->findChildren<QTableWidget *>())
							if(table->rowCount() == 3 && table->isVisible())
								elements = true;
						QVERIFY(elements);
					}
					native_opened = true;
				}
				return;
			}
			const auto close = qScopeGuard([&]() { if(form->result() != QDialog::Accepted) form->reject(); });
			form->findChild<QLineEdit *>("mdm_constraint_name")->setText(label);
			if(auto *preset = form->findChild<QComboBox *>("mdm_constraint_preset"))
			{
				const auto index = preset->findText(preset_name);
				QVERIFY(index >= 0);
				preset->setCurrentIndex(index);
				if(action_name == "mdm_new_check" && preset_name != "Custom")
					QVERIFY(form->findChild<QLineEdit *>("mdm_constraint_name")->isEnabled());
			}
			QCOMPARE(form->findChild<QLabel *>("mdm_constraint_name_preview")->text(), expected_name);
			if(auto *list = form->findChild<QListWidget *>("mdm_constraint_columns"))
				list->insertItem(0, list->takeItem(list->count() - 1));
			form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
			handled = form->result() == QDialog::Accepted;
		});
		poll.start(10);
		QTest::mouseClick(viewport->viewport(), Qt::RightButton, Qt::NoModifier, column_position(period.first ? period.first : effective));
		QTRY_VERIFY_WITH_TIMEOUT(handled && (!native || native_opened), 3000);
	};
	create("mdm_new_unique", "roomDates", {}, "bkg_roomDates_u");
	auto *unique = booking->getConstraint("bkg_roomDates_u");
	QVERIFY(unique);
	QCOMPARE(unique->getColumns(Constraint::SourceCols), (std::vector<Column *>{room_key, expiry, effective}));
	create("mdm_new_check", "nullable", "All or none", "nullable_sc");
	auto *check = booking->getConstraint("nullable_sc");
	QVERIFY(check);
	QCOMPARE(check->getExpression(), QStringLiteral("num_nonnulls(\"expiryDate\", \"effectiveDate\", rom_) IN (0, 3)"));
	create("mdm_new_check", "orderedDates", "Valid period", "orderedDates_sc", false, false);
	auto *valid = booking->getConstraint("orderedDates_sc");
	QVERIFY(valid);
	QCOMPARE(valid->getExpression(), QStringLiteral("\"expiryDate\" >= \"effectiveDate\""));
	create("mdm_new_check", "customCheck", "Custom", "customCheck_c", true);
	create("mdm_new_exclude", "customExclude", "Custom", "bkg_customExclude_e", true);
	create("mdm_new_exclude", "period", "No overlap", "bkg_period_e");
	auto *exclude = booking->getConstraint("bkg_period_e");
	QVERIFY(exclude && model->getExtension("btree_gist"));
	const auto elements = exclude->getExcludeElements();
	QCOMPARE(elements.size(), size_t(2));
	QCOMPARE(exclude->getExcludeElement(0).getOperator(), eq);
	QCOMPARE(exclude->getExcludeElement(1).getOperator(), overlap);
	const auto describe_constraints = [](Table *table) {
		QStringList descriptions;
		for(const auto &entry : Mdm::diagramConstraints(table))
			descriptions << QStringLiteral("%1 %2 %3").arg(entry.name, entry.kind, Mdm::constraintPresetLabel(entry.preset)).trimmed();
		return descriptions;
	};
	const QStringList expected {"bkg_period_e E No overlap", "bkg_roomDates_u U", "nullable_sc SC All or none",
								"orderedDates_sc SC Valid period"};
	QCOMPARE(describe_constraints(booking), expected);
	QCOMPARE(table_view->diagramConstraintCount(), 4);
	const auto room_constraints = table_view->constraintNumbers({room_key});
	QVERIFY(std::any_of(room_constraints.cbegin(), room_constraints.cend(), [unique](const auto &item) { return item.first == unique; }));
	const auto sql = model->getSourceCode(SchemaParser::SqlCode);
	QVERIFY(sql.contains("daterange(\"effectiveDate\", \"expiryDate\", '[)') WITH pg_catalog.&&"));
	QVERIFY(sql.contains("rom_ WITH pg_catalog.="));
	QVERIFY(sql.indexOf("CREATE EXTENSION") >= 0 && sql.indexOf("CREATE EXTENSION") < sql.indexOf("CREATE TABLE"));
	QVERIFY(!sql.contains("CREATE OPERATOR") && !sql.contains("DROP OPERATOR"));
	widget.getOperationList()->undoOperation();
	QVERIFY(!booking->getConstraint("bkg_period_e") && !model->getExtension("btree_gist"));
	widget.getOperationList()->redoOperation();
	QVERIFY(booking->getConstraint("bkg_period_e") && model->getExtension("btree_gist"));
	create("mdm_new_exclude", "instantPeriod", "No overlap", "bkg_instantPeriod_e", false, true,
		   {effective_dati, expiry_dati});
	auto *instant = booking->getConstraint("bkg_instantPeriod_e");
	QVERIFY(instant);
	const QString instant_range = "tstzrange(\"effectiveDati\", \"expiryDati\", '[)')";
	QCOMPARE(instant->getExcludeElements().size(), size_t(2));
	QCOMPARE(instant->getExcludeElement(0).getColumn(), room_key);
	QCOMPARE(instant->getExcludeElement(1).getExpression(), instant_range);
	create("mdm_new_exclude", "keylessPeriod", "No overlap", "bkg_keylessPeriod_e", false, false,
		   {effective_dati, expiry_dati});
	auto *keyless = booking->getConstraint("bkg_keylessPeriod_e");
	QVERIFY(keyless);
	QCOMPARE(keyless->getExcludeElements().size(), size_t(1));
	QCOMPARE(keyless->getExcludeElement(0).getExpression(), instant_range);
	create("mdm_new_exclude", "partitionedPeriod", "No overlap", "bkg_partitionedPeriod_e", false, true,
		   {effective_dati, expiry_dati}, site_key);
	auto *partitioned = booking->getConstraint("bkg_partitionedPeriod_e");
	QVERIFY(partitioned);
	QCOMPARE(partitioned->getExcludeElements().size(), size_t(3));
	QCOMPARE(partitioned->getExcludeElement(0).getColumn(), room_key);
	QCOMPARE(partitioned->getExcludeElement(1).getColumn(), site_key);
	QCOMPARE(partitioned->getExcludeElement(2).getExpression(), instant_range);
	const auto updated_sql = model->getSourceCode(SchemaParser::SqlCode);
	QVERIFY(updated_sql.contains(instant_range + " WITH pg_catalog.&&"));
	QVERIFY(updated_sql.contains("\"siteId\" WITH pg_catalog.="));
	const QStringList expected_with_instants {"bkg_instantPeriod_e E No overlap",
		"bkg_keylessPeriod_e E No overlap", "bkg_partitionedPeriod_e E No overlap", "bkg_period_e E No overlap",
		"bkg_roomDates_u U", "nullable_sc SC All or none", "orderedDates_sc SC Valid period"};
	QCOMPARE(describe_constraints(booking), expected_with_instants);
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto file = directory.filePath("mdm-constraint-presets.dbm");
	widget.saveModel(file);
	verifyUpstreamMdmExport(file, true);
	DatabaseModel loaded;
	loaded.createSystemObjects(false);
	loaded.loadModel(file);
	QVERIFY(loaded.getTable("public.booking")->getConstraint("bkg_period_e"));
	QCOMPARE(describe_constraints(loaded.getTable("public.booking")), expected_with_instants);
	QVERIFY(Mdm::systemOperator(&loaded, "=", PgSqlType("integer"), PgSqlType("integer"))->isSystemObject());
}

void ModelWidgetTest::opensTableEditorAndContextMenuWithoutSelecting()
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	const auto create_table = [&](const QString &name, const QString &mnemonic, const QPointF &position) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model->getSchema("public"));
		table->setPosition(position);
		auto *key = new Column;
		key->setName(mnemonic + '_');
		key->setType(PgSqlType("integer"));
		table->addColumn(key);
		auto *primary = new Constraint;
		primary->setName(key->getName());
		primary->setConstraintType(ConstraintType::PrimaryKey);
		primary->addColumn(key, Constraint::SourceCols);
		table->addConstraint(primary);
		model->addTable(table);
		return table;
	};
	auto *booking = create_table("booking", "bkg", {60, 110});
	auto *room = create_table("room", "rom", {405, 110});
	auto *booking_view = static_cast<TableView *>(booking->getOverlyingObject());
	auto *room_view = static_cast<TableView *>(room->getOverlyingObject());
	auto *scene = widget.getScene();
	auto *viewport = widget.getViewport();
	widget.resize(1000, 650);
	widget.show();
	scene->setSceneRect(QRectF(-100, -100, 900, 600));
	viewport->centerOn(320, 220);
	const auto title = viewport->mapFromScene(booking_view->sceneBoundingRect().topLeft() + QPointF(20, 12));
	QVERIFY(viewport->viewport()->rect().contains(title));

	const auto check_menu = [&](Table *expected, bool room_selected) {
		bool opened = false;
		QTimer poll;
		QObject::connect(&poll, &QTimer::timeout, &widget, [&]() {
			auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
			if(!menu)
				return;
			const auto close = qScopeGuard([&]() { menu->close(); });
			QCOMPARE(widget.getSelectedObjects(), (std::vector<BaseObject *>{expected}));
			QVERIFY(!booking_view->isSelected());
			QCOMPARE(room_view->isSelected(), room_selected);
			opened = true;
		});
		poll.start(10);
		QTest::mouseClick(viewport->viewport(), Qt::RightButton, Qt::NoModifier, title);
		QTRY_VERIFY_WITH_TIMEOUT(opened, 3000);
		QVERIFY(!booking_view->isSelected());
		QCOMPARE(room_view->isSelected(), room_selected);
	};
	check_menu(booking, false);
	QVERIFY(widget.getSelectedObjects().empty());
	room_view->setSelected(true);
	check_menu(room, true);
	QCOMPARE(widget.getSelectedObjects(), (std::vector<BaseObject *>{room}));

	scene->clearSelection();
	bool editor_opened = false;
	QTimer::singleShot(0, &widget, [&]() {
		if(auto *editor = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
		{
			const auto close = qScopeGuard([&]() { editor->reject(); });
			const auto *name = editor->findChild<QLineEdit *>("name_edt");
			QVERIFY(name);
			QCOMPARE(name->text(), booking->getName());
			editor_opened = true;
		}
	});
	const auto body = booking_view->sceneBoundingRect().center();
	QVERIFY(!booking_view->moduleNameAt(body));
	QTest::mouseDClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, viewport->mapFromScene(body));
	QVERIFY(editor_opened);
	QVERIFY(scene->selectedItems().isEmpty());
}

void ModelWidgetTest::retainsMdmTableSizeWhenContentIsRemoved()
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	auto *table = new Table;
	table->setName("booking");
	table->setSchema(model->getSchema("public"));
	table->setPosition({85, 90});
	const auto add_column = [table](const QString &name, const QString &type) {
		auto *column = new Column;
		column->setName(name);
		column->setType(PgSqlType::parseString(type));
		table->addColumn(column);
		table->setModified(true);
		return column;
	};
	auto *key = add_column("bkg_", "integer");
	auto *primary = new Constraint;
	primary->setName("bkg_");
	primary->setConstraintType(ConstraintType::PrimaryKey);
	primary->addColumn(key, Constraint::SourceCols);
	table->addConstraint(primary);
	add_column("code", "text");
	model->addTable(table);

	widget.resize(1060, 740);
	widget.show();
	widget.getScene()->setSceneRect(QRectF(-100, -100, 1150, 780));
	auto *viewport = widget.getViewport();
	viewport->centerOn(320, 210);
	QCoreApplication::processEvents();
	auto *view = static_cast<TableView *>(table->getOverlyingObject());
	const auto start = view->boundingRect().size();
	auto *wide = add_column("detailedReferenceForTheScheduledBooking", "varchar(180)");
	const auto with_column = view->boundingRect().size();
	QVERIFY(with_column.width() > start.width() && with_column.height() > start.height());

	auto *check = new Constraint;
	check->setName("bkg_codePresent_c");
	check->setConstraintType(ConstraintType::Check);
	check->setExpression("code IS NOT NULL");
	table->addConstraint(check);
	table->setModified(true);
	const auto expanded = view->boundingRect().size();
	QVERIFY(expanded.height() > with_column.height());
	const auto remove = [&](TableObject *object) {
		widget.getOperationList()->registerObject(object, Operation::ObjRemoved, table->getObjectIndex(object), table);
		table->removeObject(object);
		table->setModified(true);
	};
	remove(wide);
	QCOMPARE(view->boundingRect().size(), expanded);
	remove(check);
	QCOMPARE(view->boundingRect().size(), expanded);
	add_column("status", "integer");
	QCOMPARE(view->boundingRect().size(), expanded);

	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto file = directory.filePath("retained-size.dbm");
	widget.saveModel(file);
	verifyUpstreamMdmExport(file, false);
	ModelWidget reopened;
	reopened.getDatabaseModel()->createSystemObjects(false);
	reopened.loadModel(file);
	auto *loaded = reopened.getDatabaseModel()->getTable("public.booking");
	QVERIFY(loaded && loaded->getOverlyingObject());
	QCOMPARE(static_cast<TableView *>(loaded->getOverlyingObject())->boundingRect().size(), expanded);

	const bool grid = ObjectsScene::isAlignObjectsToGrid();
	const auto restore_grid = qScopeGuard([&]() { ObjectsScene::setAlignObjectsToGrid(grid); });
	ObjectsScene::setAlignObjectsToGrid(false);
	const auto corner = viewport->mapFromScene(view->sceneBoundingRect().bottomRight() - QPointF(3, 3));
	QVERIFY(viewport->viewport()->rect().contains(corner));
	const auto smaller = corner - QPoint(40, 20);
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, corner);
	QTest::mouseMove(viewport->viewport(), smaller);
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, smaller);
	const auto resized = view->boundingRect().size();
	QVERIFY(resized.width() < expanded.width() && resized.height() < expanded.height());
	widget.getOperationList()->undoOperation();
	QCOMPARE(view->boundingRect().size(), expanded);
	widget.getOperationList()->redoOperation();
	QCOMPARE(view->boundingRect().size(), resized);
}

void ModelWidgetTest::connectsAndRewiresExistingMdmModules()
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	const auto create_table = [&](const QString &name, const QString &key_name, const QPointF &position) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model->getObject("public", ObjectType::Schema));
		table->setPosition(position);
		auto *key = new Column;
		key->setName(key_name);
		key->setType(PgSqlType("integer"));
		table->addColumn(key);
		auto *primary = new Constraint;
		primary->setName(key_name);
		primary->setConstraintType(ConstraintType::PrimaryKey);
		primary->addColumn(key, Constraint::SourceCols);
		table->addConstraint(primary);
		model->addTable(table);
		return table;
	};
	const auto create_fk = [&](Table *owner, Table *target, const QString &name, const QString &column_name, bool ownership) {
		auto *column = new Column;
		column->setName(column_name);
		column->setType(PgSqlType("integer"));
		owner->addColumn(column);
		auto *fk = new Constraint;
		fk->setName(name);
		fk->setConstraintType(ConstraintType::ForeignKey);
		fk->setReferencedTable(target);
		fk->addColumn(column, Constraint::SourceCols);
		fk->addColumn(target->getPrimaryKey()->getColumn(0, Constraint::SourceCols), Constraint::ReferencedCols);
		if(ownership)
			fk->setActionType(ActionType(ActionType::Cascade), Constraint::DeleteAction);
		owner->addConstraint(fk);
		auto *index = new Index;
		index->setName(Mdm::foreignKeyIndexName(name));
		index->setIndexingType(IndexingType(IndexingType::Btree));
		index->addIndexElement(column, nullptr, nullptr, false, true, false);
		owner->addIndex(index);
		model->updateTableFKRelationships(owner);
		return fk;
	};
	auto *person = create_table("person", "per_", {0, 0});
	auto *company = create_table("company", "com_", {280, 500});
	auto *vendor = create_table("vendor", "ven_", {0, 370});
	auto *employee = create_table("per_employee", "peremp_", {280, 150});
	auto *address = create_table("peremp_address", "perempadr_", {540, 150});
	auto *ledger = create_table("ledger", "led_", {540, 370});
	// Give both anchors room to translate along the test's vertical segment.
	for(auto *table : {company, employee})
	{
		auto layout = table->getDiagramLayout();
		layout.table_size = QSizeF(220, 1);
		table->setDiagramLayout(layout);
		table->setModified(true);
	}
	auto *former_fk = create_fk(employee, person, "peremp1__", "per__", true);
	create_fk(address, employee, "perempadr1__", "peremp__", true);
	auto *billing = create_fk(ledger, address, "led_perempadr_billing", "perempadr_billing", false);
	auto *note = new Column;
	note->setName("contactNote");
	note->setType(PgSqlType::parseString("varchar(51)"));
	person->addColumn(note);
	person->resetHashCode();
	person->setModified(true);

	widget.resize(1040, 740);
	widget.show();
	QCoreApplication::processEvents();
	auto *viewport = widget.getViewport();
	widget.getScene()->setSceneRect(QRectF(-200, -200, 1100, 900));
	viewport->centerOn(320, 210);
	const auto column_part = [&](Column *column, TableObjectView::ChildObjectId part) {
		for(auto *item : widget.getScene()->items())
		{
			auto *row = dynamic_cast<TableObjectView *>(item);
			if(row && row->isVisible() && row->getUnderlyingObject() == column)
			{
				auto *label = row->getChildObject(part);
				return viewport->mapFromScene(row->mapToScene(label->boundingRect().center() + label->pos()));
			}
		}
		return QPoint(-1, -1);
	};
	const auto indicator = column_part(note, TableObjectView::ObjDescriptor);
	QVERIFY(viewport->viewport()->rect().contains(indicator));
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, indicator);
	QVERIFY(!note->isNotNull());
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, indicator);
	QVERIFY(note->isNotNull());
	widget.getScene()->clearSelection();
	widget.getOperationList()->undoOperation();
	QVERIFY(!note->isNotNull());

	const auto edit_field = [&](TableObjectView::ChildObjectId part, const QString &name, const QString &type, const QString &expected_type) {
		const auto hit = column_part(note, part);
		QVERIFY(viewport->viewport()->rect().contains(hit));
		bool found = false;
		QStringList offered_types;
		QTimer::singleShot(0, &widget, [&]() {
			auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!dialog || dialog->objectName() != "mdm_edit_column_form")
				return;
			auto *name_edit = dialog->findChild<QLineEdit *>("mdm_edit_column_name");
			auto *type_edit = dialog->findChild<QComboBox *>("mdm_edit_column_type");
			auto *optional = dialog->findChild<QCheckBox *>("mdm_edit_column_optional");
			found = name_edit && type_edit && optional;
			if(found)
			{
				for(int idx = 0; idx < type_edit->count(); ++idx)
					offered_types << type_edit->itemText(idx);
				name_edit->setText(name);
				if(!type.isEmpty())
					type_edit->setCurrentText(type);
				optional->setChecked(false);
				dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
			}
			if(dialog->result() != QDialog::Accepted)
				dialog->reject();
		});
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
		QVERIFY(found);
		const QStringList standard_types {"smallint", "integer", "bigint", "numeric", "boolean", "text",
										  "varchar", "date", "time", "timestamptz", "uuid", "inet", "bytea"};
		QCOMPARE(offered_types, standard_types);
		QCOMPARE(note->getName(), name);
		QCOMPARE(note->getType().getTypeSql(), expected_type);
		QVERIFY(note->isNotNull());
	};
	edit_field(TableObjectView::NameLabel, "contactDetail", {}, "varchar(51)");
	edit_field(TableObjectView::TypeLabel, "contactDetail", "integer", "integer");
	widget.getOperationList()->undoOperation();
	QCOMPARE(note->getType().getTypeSql(), QStringLiteral("varchar(51)"));

	const auto center = [&](Table *table) {
		auto *view = dynamic_cast<TableView *>(table->getOverlyingObject());
		return viewport->mapFromScene(view->sceneBoundingRect().center());
	};
	bool found_form = false, has_outside_path = false;
	QString error;
	const auto confirm = [&]() {
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form || form->objectName() != "mdm_relationship_form")
				return;
			found_form = true;
			has_outside_path = form->findChild<QCheckBox *>("mdm_outside_path") != nullptr;
			form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
			if(form->result() != QDialog::Accepted)
			{
				error = form->findChild<QLabel *>("mdm_form_error")->text();
				form->reject();
			}
		});
	};
	auto *action = widget.findChild<QAction *>("mdm_ownership");
	QVERIFY(action);
	action->trigger();
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, center(company));
	QTest::mouseMove(viewport->viewport(), center(employee));
	confirm();
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, center(employee));
	QVERIFY(found_form);
	QVERIFY2(error.isEmpty(), qPrintable(error));
	QCOMPARE(model->getObjectCount(ObjectType::Table), 6u);
	QCOMPARE(employee->getName(), QStringLiteral("com_employee"));
	QCOMPARE(address->getPrimaryKey()->getName(), QStringLiteral("comempadr_"));
	QCOMPARE(billing->getName(), QStringLiteral("led_comempadr_billing"));
	QVERIFY(ledger->getIndex("led_comempadr_billing_f"));
	QCOMPARE(billing->getColumn(0, Constraint::SourceCols)->getName(), QStringLiteral("comempadr_billing"));
	const auto former = Mdm::describeLink(model->getRelationship(employee, former_fk->getReferencedTable(), former_fk));
	QVERIFY(former && former->kind == Mdm::Kind::Ownership && !former->in_path);
	QVERIFY(former_fk->getColumn(0, Constraint::SourceCols)->getAlias().startsWith("@x:"));

	auto *fk = employee->getConstraint("comemp1__");
	QVERIFY(fk);
	QVERIFY(employee->getIndex("comemp1___f"));
	auto *relationship = model->getRelationship(employee, company, fk);
	QVERIFY(relationship);
	QCOMPARE(relationship->getName(), fk->getName());
	auto *relationship_view = dynamic_cast<RelationshipView *>(relationship->getOverlyingObject());
	QVERIFY(relationship_view);
	const auto saved_line_style = RelationshipView::getLineStyle();
	const auto restore_line_style = qScopeGuard([&]() { RelationshipView::setLineStyle(saved_line_style); });
	const bool saved_grid = ObjectsScene::isAlignObjectsToGrid();
	const auto restore_grid = qScopeGuard([&]() { ObjectsScene::setAlignObjectsToGrid(saved_grid); });
	ObjectsScene::setAlignObjectsToGrid(true);
	RelationshipView::setLineStyle(RelationshipView::OrthogonalLines);
	relationship_view->invalidateRoute();
	QCOMPARE(relationship_view->getDiagramRoute().size(), size_t(2));
	QVERIFY(relationship_view->getMdmOptionalityPoint().has_value());
	const auto optionality_hit = viewport->mapFromScene(*relationship_view->getMdmOptionalityPoint());
	QVERIFY(fk->getColumn(0, Constraint::SourceCols)->isNotNull());
	const auto unmodified_layout = relationship->getDiagramLayout();
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, optionality_hit);
	QVERIFY(fk->getColumn(0, Constraint::SourceCols)->isNotNull());
	widget.getScene()->clearSelection();
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, optionality_hit);
	QVERIFY(!fk->getColumn(0, Constraint::SourceCols)->isNotNull());
	QVERIFY(!Mdm::describeLink(relationship)->mandatory);
	QVERIFY(relationship->getDiagramLayout().anchors == unmodified_layout.anchors);
	QVERIFY(relationship->getDiagramLayout().route == unmodified_layout.route);
	widget.getOperationList()->undoOperation();
	QVERIFY(fk->getColumn(0, Constraint::SourceCols)->isNotNull());
	widget.getOperationList()->redoOperation();
	QVERIFY(!fk->getColumn(0, Constraint::SourceCols)->isNotNull());
	QCOMPARE(viewport->mapFromScene(*relationship_view->getMdmOptionalityPoint()), optionality_hit);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, optionality_hit);
	QVERIFY(fk->getColumn(0, Constraint::SourceCols)->isNotNull());

	const auto marker_drag_end = optionality_hit + QPoint(40, 0);
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, optionality_hit);
	QTest::mouseMove(viewport->viewport(), marker_drag_end);
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, marker_drag_end);
	QVERIFY(fk->getColumn(0, Constraint::SourceCols)->isNotNull());
	QVERIFY(relationship->getDiagramLayout().route != unmodified_layout.route);
	widget.getOperationList()->undoOperation();
	QCOMPARE(relationship->getDiagramLayout().route, unmodified_layout.route);

	QLineF longest_segment;
	for(auto *item : relationship_view->childItems())
	{
		auto *line = dynamic_cast<QGraphicsLineItem *>(item);
		if(line && line->line().length() > longest_segment.length())
			longest_segment = QLineF(line->mapToScene(line->line().p1()), line->mapToScene(line->line().p2()));
	}
	QVERIFY(longest_segment.length() > 45);
	const auto segment_start = viewport->mapFromScene(longest_segment.center());
	const auto segment_end = segment_start + (std::abs(longest_segment.dx()) > std::abs(longest_segment.dy()) ? QPoint(0, 30) : QPoint(30, 0));
	relationship_view->setSelected(true);
	QVERIFY(relationship_view->contains(relationship_view->mapFromScene(longest_segment.center())));
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::ShiftModifier, segment_start);
	auto *grabber = widget.getScene()->mouseGrabberItem();
	QVERIFY(grabber);
	QCOMPARE(grabber->topLevelItem(), static_cast<QGraphicsItem *>(relationship_view));
	QTest::mouseMove(viewport->viewport(), segment_end);
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::ShiftModifier, segment_end);
	QVERIFY(!relationship->getSegmentShifts().empty());
	relationship_view->invalidateRoute();
	const auto shifted_route = relationship_view->getDiagramRoute();
	const bool horizontal = std::abs(longest_segment.dx()) > std::abs(longest_segment.dy());
	const auto expected_shift = ObjectsScene::alignPointToGrid(longest_segment.center() + viewport->mapToScene(segment_end) -
															   viewport->mapToScene(segment_start));
	bool segment_on_grid = false;
	for(size_t idx = 1; idx < shifted_route.size(); ++idx)
	{
		const auto a = horizontal ? shifted_route[idx - 1].y() : shifted_route[idx - 1].x();
		const auto b = horizontal ? shifted_route[idx].y() : shifted_route[idx].x();
		segment_on_grid |= std::abs(a - b) < 0.01 && std::abs(a - (horizontal ? expected_shift.y() : expected_shift.x())) < 0.01;
	}
	QVERIFY(segment_on_grid);
	QVERIFY(relationship->getDiagramLayout().isEmpty());
	widget.getOperationList()->undoOperation();
	QVERIFY(relationship->getSegmentShifts().empty());
	relationship_view->invalidateRoute();
	const auto employee_position = employee->getPosition(), company_position = company->getPosition();
	const auto source_before = relationship_view->getMdmEndpoint(BaseRelationship::SrcTable);
	const auto target_before = relationship_view->getMdmEndpoint(BaseRelationship::DstTable);
	const auto translated = segment_start + QPoint(34, 30);
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, segment_start);
	QTest::mouseMove(viewport->viewport(), translated);
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, translated);
	const auto translated_route = relationship->getDiagramLayout().route;
	QVERIFY(translated_route.size() >= 2);
	QVERIFY(relationship_view->getMdmEndpoint(BaseRelationship::SrcTable) != source_before);
	QVERIFY(relationship_view->getMdmEndpoint(BaseRelationship::DstTable) != target_before);
	QCOMPARE(employee->getPosition(), employee_position);
	QCOMPARE(company->getPosition(), company_position);
	const auto rendered_route = relationship_view->getDiagramRoute();
	const auto pointer = viewport->mapToScene(translated);
	const auto scene_delta = pointer - viewport->mapToScene(segment_start);
	const auto grabbed = horizontal ? QPointF(pointer.x(), longest_segment.y1() + scene_delta.y()) :
									  QPointF(longest_segment.x1() + scene_delta.x(), pointer.y());
	const auto grid_point = ObjectsScene::alignPointToGrid(grabbed);
	bool route_on_grid = false;
	for(size_t idx = 1; idx < rendered_route.size(); ++idx)
	{
		QVERIFY(rendered_route[idx].x() == rendered_route[idx - 1].x() || rendered_route[idx].y() == rendered_route[idx - 1].y());
		const auto segment = QRectF(rendered_route[idx - 1], rendered_route[idx]).normalized();
		route_on_grid |= segment.adjusted(-0.01, -0.01, 0.01, 0.01).contains(grid_point);
	}
	QVERIFY(route_on_grid);
	ObjectsScene::setAlignObjectsToGrid(false);
	QTemporaryDir moved_model;
	QVERIFY(moved_model.isValid());
	const auto moved_file = moved_model.filePath("translated.dbm");
	relationship->setName("rel_legacy_employee_company");
	widget.saveModel(moved_file);
	relationship->setName(fk->getName());
	verifyUpstreamMdmExport(moved_file, true);
	{
		ModelWidget reopened;
		auto *loaded = reopened.getDatabaseModel();
		loaded->createSystemObjects(false);
		reopened.loadModel(moved_file);
		auto *restored = loaded->getRelationship(relationship->getName());
		QVERIFY(restored && restored->getDiagramLayout().route_snapshot);
		QVERIFY(restored->getDiagramLayout().route == translated_route);
		auto *restored_view = dynamic_cast<RelationshipView *>(restored->getOverlyingObject());
		QVERIFY(restored_view);
		QCOMPARE(restored_view->getDiagramRoute(), rendered_route);
	}

	const auto reset_at_marker = viewport->mapFromScene(*relationship_view->getMdmOptionalityPoint());
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, reset_at_marker);
	QTest::mouseDClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, reset_at_marker);
	QVERIFY(relationship->getDiagramLayout().isEmpty());
	QVERIFY(fk->getColumn(0, Constraint::SourceCols)->isNotNull());
	widget.getOperationList()->undoOperation();
	QVERIFY(relationship->getDiagramLayout().route == translated_route);

	QTest::mouseDClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, viewport->mapFromScene(grid_point));
	QVERIFY(relationship->getDiagramLayout().isEmpty());
	widget.getOperationList()->undoOperation();
	QVERIFY(relationship->getDiagramLayout().route == translated_route);
	widget.getOperationList()->undoOperation();
	QVERIFY(relationship->getDiagramLayout().isEmpty());
	auto *employee_view = dynamic_cast<TableView *>(employee->getOverlyingObject());
	QVERIFY(employee_view);
	const auto employee_bounds = employee_view->sceneBoundingRect();
	const auto fixed_target = relationship_view->getMdmEndpoint(BaseRelationship::DstTable);
	const auto resize_start = viewport->mapFromScene(employee_bounds.bottomRight() - QPointF(5, 5));
	const auto resize_end = resize_start + QPoint(42, 33);
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, resize_start);
	QTest::mouseMove(viewport->viewport(), resize_end);
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, resize_end);
	QVERIFY(employee_view->sceneBoundingRect().width() > employee_bounds.width());
	QCOMPARE(relationship->getDiagramLayout().anchors[0].side, DiagramSide::Automatic);
	QVERIFY(QLineF(relationship_view->getMdmEndpoint(BaseRelationship::DstTable), fixed_target).length() < 0.01);
	widget.getOperationList()->undoOperation();
	QCOMPARE(employee_view->sceneBoundingRect(), employee_bounds);
	QVERIFY(relationship->getDiagramLayout().isEmpty());
	RelationshipView::setLineStyle(saved_line_style);
	relationship_view->invalidateRoute();
	const auto from = viewport->mapFromScene(relationship_view->getMdmEndpoint(BaseRelationship::DstTable));
	found_form = false;
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::AltModifier, from);
	QTest::mouseMove(viewport->viewport(), center(vendor));
	confirm();
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::AltModifier, center(vendor));
	QVERIFY(found_form);
	QVERIFY2(error.isEmpty(), qPrintable(error));
	QCOMPARE(fk->getReferencedTable(), static_cast<BaseTable *>(vendor));
	QVERIFY(employee->getIndex("venemp1___f"));
	QVERIFY(!employee->getIndex("comemp1___f"));
	QCOMPARE(employee->getPrimaryKey()->getName(), QStringLiteral("venemp_"));
	QCOMPARE(address->getPrimaryKey()->getName(), QStringLiteral("venempadr_"));
	QCOMPARE(billing->getName(), QStringLiteral("led_venempadr_billing"));
	QVERIFY(ledger->getIndex("led_venempadr_billing_f"));
	widget.getOperationList()->undoOperation();
	QCOMPARE(fk->getReferencedTable(), static_cast<BaseTable *>(company));
	QCOMPARE(address->getPrimaryKey()->getName(), QStringLiteral("comempadr_"));
	widget.getOperationList()->redoOperation();
	QCOMPARE(fk->getReferencedTable(), static_cast<BaseTable *>(vendor));
	QCOMPARE(address->getPrimaryKey()->getName(), QStringLiteral("venempadr_"));

	auto *vendor_column = employee->getColumn("ven__");
	QVERIFY(vendor_column);
	const auto enable_effectivity = [&](Table *table) {
		bool accepted = false;
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form)
				return;
			const auto close = qScopeGuard([&]() { if(!accepted) form->reject(); });
			form->findChild<QCheckBox *>("mdm_standard_effectiveDate")->setChecked(true);
			form->findChild<QCheckBox *>("mdm_standard_expiryDate")->setChecked(true);
			form->findChild<QPushButton *>("accept_btn")->click();
			accepted = form->result() == QDialog::Accepted;
		});
		widget.showObjectForm(ObjectType::Table, table);
		QVERIFY(accepted);
	};
	enable_effectivity(employee);
	auto *employee_effectivity = Mdm::standardEffectivityConstraint(employee);
	QVERIFY(employee_effectivity);
	const auto owner_columns = [](Constraint *constraint) {
		QSet<Column *> columns;
		for(auto &element : constraint->getExcludeElements())
			if(auto *column = element.getColumn())
				columns.insert(column);
		return columns;
	};
		QCOMPARE(owner_columns(employee_effectivity), (QSet<Column *>{vendor_column}));
	const auto create_unique = [&](const QString &name, bool composite) {
		auto *unique = new Constraint;
		unique->setName(name);
		unique->setConstraintType(ConstraintType::Unique);
		unique->addColumn(vendor_column, Constraint::SourceCols);
		if(composite)
			unique->addColumn(employee->getPrimaryKey()->getColumn(0, Constraint::SourceCols), Constraint::SourceCols);
		employee->addConstraint(unique);
	};
	create_unique("one_link_u", false);
	create_unique("link_and_owner_u", true);
	auto *rewired = dynamic_cast<RelationshipView *>(model->getRelationship(employee, vendor, fk)->getOverlyingObject());
	QVERIFY(rewired);
	const auto endpoint = viewport->mapFromScene(rewired->getMdmEndpoint(BaseRelationship::DstTable));
	const auto empty = viewport->mapFromScene(QPointF(480, 440));
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::AltModifier, endpoint);
	QTest::mouseMove(viewport->viewport(), empty);
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::AltModifier, empty);
	QVERIFY(!employee->getColumn("ven__"));
	QVERIFY(!employee->getIndex("venemp1___f"));
	QVERIFY(!employee->getConstraint("one_link_u"));
	QCOMPARE(employee->getConstraint("link_and_owner_u")->getColumnCount(Constraint::SourceCols), 1u);
	QCOMPARE(employee->getPrimaryKey()->getName(), QStringLiteral("emp_"));
	QCOMPARE(Mdm::standardEffectivityConstraint(employee), employee_effectivity);
	QCOMPARE(owner_columns(employee_effectivity), (QSet<Column *>{}));
	QCOMPARE(billing->getName(), QStringLiteral("led_empadr_billing"));
	QVERIFY(ledger->getIndex("led_empadr_billing_f"));
	widget.getOperationList()->undoOperation();
	QVERIFY(employee->getColumn("ven__"));
	QVERIFY(employee->getConstraint("one_link_u"));
	QCOMPARE(employee->getConstraint("link_and_owner_u")->getColumnCount(Constraint::SourceCols), 2u);
	QCOMPARE(employee->getPrimaryKey()->getName(), QStringLiteral("venemp_"));
	QCOMPARE(owner_columns(employee_effectivity), (QSet<Column *>{vendor_column}));

	create_fk(company, vendor, "com_ven__billing", "ven__billing", true);
	enable_effectivity(company);
	auto *company_effectivity = Mdm::standardEffectivityConstraint(company);
	QVERIFY(company_effectivity);
	QCOMPARE(company_effectivity->getExcludeElements().size(), size_t(1));
	const auto company_pos = center(company);
	const auto detour = company_pos + QPoint(40, 35);
	found_form = false;
	action->trigger();
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, company_pos);
	QTest::mouseMove(viewport->viewport(), detour);
	QTest::mouseMove(viewport->viewport(), company_pos);
	confirm();
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, company_pos);
	QVERIFY(found_form);
	QVERIFY2(error.isEmpty(), qPrintable(error));
	auto *self_fk = company->getConstraint("com0__");
	QVERIFY(self_fk);
	auto *self_relationship = model->getRelationship(company, company, self_fk);
	const auto self_link = Mdm::describeLink(self_relationship);
	QVERIFY(self_link && self_link->kind == Mdm::Kind::Ownership && !self_link->in_path);
	QCOMPARE(company_effectivity->getExcludeElements().size(), size_t(1));
	QCOMPARE(owner_columns(company_effectivity), (QSet<Column *>{}));
	bool found_label = false;
	QTimer::singleShot(0, &widget, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form)
			return;
		auto *label = form->findChild<QLineEdit *>("mdm_relationship_suffix");
		found_label = label && label->isVisible();
		if(!found_label)
		{
			form->reject();
			return;
		}
		label->setText("secondary");
		form->findChild<QPushButton *>("accept_btn")->click();
	});
	widget.showObjectForm(ObjectType::BaseRelationship, self_relationship);
	QVERIFY(found_label);
	QCOMPARE(self_fk->getName(), QStringLiteral("com0__secondary"));
	QVERIFY(company->getColumn("com__secondary"));
	QVERIFY(company->getIndex("com0__secondary_f"));
	QCOMPARE(Mdm::describeLink(self_relationship)->role, QStringLiteral("secondary"));

	auto *status = create_table("per_status_d", "persts_", {570, 0});
	auto *ordinal = new Column;
	ordinal->setName("ordinal");
	ordinal->setType(PgSqlType("integer"));
	ordinal->setNotNull(true);
	status->addColumn(ordinal);
	status->resetHashCode();
	status->setModified(true);
	for(auto part : {TableObjectView::ObjDescriptor, TableObjectView::NameLabel, TableObjectView::TypeLabel})
	{
		const auto hit = column_part(ordinal, part);
		QVERIFY(viewport->viewport()->rect().contains(hit));
		bool opened = false;
		QTimer::singleShot(0, &widget, [&]() {
			if(auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
			{
				opened = true;
				dialog->reject();
			}
		});
		const auto operation = widget.getOperationList()->getCurrentIndex();
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, hit);
		QCoreApplication::processEvents();
		QVERIFY(!opened);
		QCOMPARE(widget.getOperationList()->getCurrentIndex(), operation);
		QVERIFY(ordinal->isNotNull());
	}
	auto *original_description = create_fk(person, status, "per0sts_", "persts_", false);
	const auto describe_fk = [&](Constraint *key) {
		return Mdm::describeLink(model->getRelationship(key->getParentTable(), key->getReferencedTable(), key));
	};
	const auto original_link = describe_fk(original_description);
	QVERIFY(original_link && original_link->kind == Mdm::Kind::Descriptive && original_link->in_path);
	auto *descriptive_action = widget.findChild<QAction *>("mdm_descriptive");
	QVERIFY(descriptive_action);
	const auto connect_vendor_to_status = [&]() {
		found_form = false;
		error.clear();
		descriptive_action->trigger();
		QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, center(vendor));
		QTest::mouseMove(viewport->viewport(), center(status));
		confirm();
		QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, center(status));
		QVERIFY(found_form);
		QVERIFY(!has_outside_path);
	};
	const auto before_conflict = widget.getOperationList()->getCurrentIndex();
	connect_vendor_to_status();
	QVERIFY2(error.contains("Remove that relationship manually"), qPrintable(error));
	QCOMPARE(widget.getOperationList()->getCurrentIndex(), before_conflict);
	QCOMPARE(status->getName(), QStringLiteral("per_status_d"));
	QVERIFY(!vendor->getConstraint("ven0sts_"));
	const auto unchanged = describe_fk(original_description);
	QVERIFY(unchanged && unchanged->kind == Mdm::Kind::Descriptive && unchanged->in_path);

	auto *original_relation = model->getRelationship(person, status, original_description);
	QVERIFY(original_relation);
	auto *original_view = dynamic_cast<RelationshipView *>(original_relation->getOverlyingObject());
	QVERIFY(original_view);
	const auto status_endpoint = viewport->mapFromScene(original_view->getMdmEndpoint(BaseRelationship::DstTable));
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::AltModifier, status_endpoint);
	QTest::mouseMove(viewport->viewport(), empty);
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::AltModifier, empty);
	QCOMPARE(status->getName(), QStringLiteral("status_d"));
	connect_vendor_to_status();
	QVERIFY2(error.isEmpty(), qPrintable(error));
	QCOMPARE(status->getName(), QStringLiteral("ven_status_d"));
	auto *new_description = vendor->getConstraint("ven0sts_");
	QVERIFY(new_description);
	const auto new_link = describe_fk(new_description);
	QVERIFY(new_link && new_link->kind == Mdm::Kind::Descriptive && new_link->in_path && new_link->mandatory);
	QVERIFY(!person->getConstraint("per0sts_"));
	widget.getOperationList()->undoOperation();
	QCOMPARE(status->getName(), QStringLiteral("status_d"));
	widget.getOperationList()->undoOperation();
	QCOMPARE(status->getName(), QStringLiteral("per_status_d"));
	const auto restored = describe_fk(original_description);
	QVERIFY(restored && restored->kind == Mdm::Kind::Descriptive && restored->in_path);

	auto *person_view = dynamic_cast<TableView *>(person->getOverlyingObject());
	QVERIFY(person_view);
	const auto bounds = person_view->sceneBoundingRect();
	QList<QPoint> mnemonic_points;
	for(int y = 0; y < 35; ++y)
	{
		const auto point = viewport->mapFromScene(QPointF(bounds.left() + 14, bounds.bottom() - y));
		if(viewport->viewport()->rect().contains(point) && person_view->moduleMnemonicAt(viewport->mapToScene(point)))
			mnemonic_points.append(point);
	}
	QVERIFY(!mnemonic_points.isEmpty());
	const auto mnemonic_pos = mnemonic_points[mnemonic_points.size() / 2];
	bool editor_opened = false, renamed = false, rejected_duplicate = false;
	QTimer poll;
	QObject::connect(&poll, &QTimer::timeout, &widget, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form || form->objectName() != "mdm_module_identity_form")
			return;
		editor_opened = true;
		poll.stop();
		const auto close_on_failure = qScopeGuard([&]() { if(form->result() != QDialog::Accepted) form->reject(); });
		auto *name = form->findChild<QLineEdit *>("mdm_identity_name");
		auto *mnemonic = form->findChild<QLineEdit *>("mdm_identity_mnemonic");
		QVERIFY(name && mnemonic);
		QCOMPARE(name->text(), QString("person"));
		QCOMPARE(mnemonic->text(), QString("per"));
		auto *accept = form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
		name->setText("contactPerson");
		mnemonic->setText("ven");
		accept->click();
		rejected_duplicate = form->isVisible() && person->getName() == "person";
		mnemonic->setText("PSN");
		accept->click();
		renamed = form->result() == QDialog::Accepted;
	});
	poll.start(10);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, mnemonic_pos);
	QTRY_VERIFY(editor_opened);
	QVERIFY(renamed && rejected_duplicate);
	QCOMPARE(model->getTable("public.contactPerson"), person);
	QCOMPARE(person->getPrimaryKey()->getName(), QString("psn_"));
	QCOMPARE(model->getTable("public.psn_status_d"), status);
	QVERIFY(person->getConstraint("psn0sts_") && person->getIndex("psn0sts__f"));
	QVERIFY(model->getRelationship("psn0sts_"));
	QVERIFY(!model->getRelationship("per0sts_"));
	const auto renamed_link = describe_fk(original_description);
	QVERIFY(renamed_link && renamed_link->kind == Mdm::Kind::Descriptive && renamed_link->in_path);
	widget.getOperationList()->undoOperation();
	QCOMPARE(model->getTable("public.person"), person);
	QCOMPARE(model->getTable("public.per_status_d"), status);
	QVERIFY(person->getConstraint("per0sts_") && person->getIndex("per0sts__f"));
	QVERIFY(model->getRelationship("per0sts_"));
	QVERIFY(!model->getRelationship("psn0sts_"));
	widget.getOperationList()->redoOperation();
	QCOMPARE(model->getTable("public.contactPerson"), person);
	QCOMPARE(model->getTable("public.psn_status_d"), status);
	QVERIFY(model->getRelationship("psn0sts_"));
	const auto renamed_file = moved_model.filePath("renamed.dbm");
	widget.saveModel(renamed_file);
	verifyUpstreamMdmExport(renamed_file, true);

	auto *incoming = create_fk(vendor, person, "ven_psn_contact", "psn_contact", false);
	QVERIFY(model->getRelationship("ven_psn_contact"));
	widget.getScene()->clearSelection();
	QVERIFY(QMetaObject::invokeMethod(&widget, "configurePopupMenu", Qt::DirectConnection, Q_ARG(BaseObject *, person)));
	int dialogs = 0;
	QString deletion_error;
	QTimer confirm_deletion;
	QObject::connect(&confirm_deletion, &QTimer::timeout, [&]() {
		if(auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
		{
			++dialogs;
			if(dialogs > 1)
				if(auto *label = dialog->findChild<QLabel *>("msg_lbl"))
					deletion_error = label->text();
			dialog->accept();
		}
	});
	confirm_deletion.start(20);
	QVERIFY(QMetaObject::invokeMethod(&widget, "removeObjects", Qt::DirectConnection, Q_ARG(bool, false)));
	confirm_deletion.stop();
	QVERIFY2(dialogs == 1, qPrintable(deletion_error));
	QVERIFY(!model->getTable("public.contactPerson"));
	QVERIFY(!model->getRelationship("psn0sts_") && !model->getRelationship("ven_psn_contact"));
	QVERIFY(!vendor->getConstraint("ven_psn_contact") && !vendor->getIndex("ven_psn_contact_f") && !vendor->getColumn("psn_contact"));
	QCOMPARE(model->getTable("public.status_d"), status);
	widget.getOperationList()->undoOperation();
	QCOMPARE(model->getTable("public.contactPerson"), person);
	QCOMPARE(model->getTable("public.psn_status_d"), status);
	QVERIFY(model->getRelationship("psn0sts_") && model->getRelationship("ven_psn_contact"));
	QCOMPARE(vendor->getConstraint("ven_psn_contact"), incoming);
	QVERIFY(vendor->getIndex("ven_psn_contact_f") && vendor->getColumn("psn_contact"));
	widget.getOperationList()->redoOperation();
	QVERIFY(!model->getTable("public.contactPerson"));
	QVERIFY(!model->getRelationship("psn0sts_") && !model->getRelationship("ven_psn_contact"));
	QCOMPARE(model->getTable("public.status_d"), status);

	auto *membership_action = widget.findChild<QAction *>("mdm_membership");
	QVERIFY(membership_action);
	auto *status_view = static_cast<TableView *>(status->getOverlyingObject());
	auto *scene = widget.getScene();
	viewport->centerOn(320, 320);
	const auto physical_count = model->getObjectCount(ObjectType::BaseRelationship);
	dialogs = 0;
	confirm_deletion.start(20);
	membership_action->trigger();
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, center(vendor));
	QTest::mouseMove(viewport->viewport(), center(status));
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, center(status));
	confirm_deletion.stop();
	QCOMPARE(dialogs, 0);
	QCOMPARE(model->getTable("public.ven_status_d"), status);
	QCOMPARE(model->getObjectCount(ObjectType::BaseRelationship), physical_count);
	scene->refreshModuleMemberships();
	const auto membership_route = scene->moduleMembershipRoute(status_view);
	QVERIFY(!membership_route.empty());
	confirm_deletion.start(20);
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::AltModifier, viewport->mapFromScene(membership_route.front()));
	QTest::mouseMove(viewport->viewport(), center(company));
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::AltModifier, center(company));
	confirm_deletion.stop();
	QCOMPARE(dialogs, 0);
	QCOMPARE(model->getTable("public.com_status_d"), status);
	QCOMPARE(model->getObjectCount(ObjectType::BaseRelationship), physical_count);
	widget.getOperationList()->undoOperation();
	QCOMPARE(model->getTable("public.ven_status_d"), status);
}

void ModelWidgetTest::drawsMembershipEndpointDuringTableDrag()
{
	const bool saved_placeholders = BaseObjectView::isPlaceholderEnabled();
	const auto restore = qScopeGuard([&]() { BaseObjectView::setPlaceholderEnabled(saved_placeholders); });
	BaseObjectView::setPlaceholderEnabled(false);

	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	const auto create_table = [&](const QString &name, const QString &key_name, const QPointF &position) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model->getObject("public", ObjectType::Schema));
		table->setPosition(position);
		auto *column = new Column;
		column->setName(key_name);
		column->setType(PgSqlType("integer"));
		table->addColumn(column);
		auto *primary = new Constraint;
		primary->setName(key_name);
		primary->setConstraintType(ConstraintType::PrimaryKey);
		primary->addColumn(column, Constraint::SourceCols);
		table->addConstraint(primary);
		model->addTable(table);
		return table;
	};
	auto *parent = create_table("crm_m", "crm_", {0, 0});
	auto *child = create_table("crm_customer", "crmcus_", {280, 220});
	widget.resize(1000, 700);
	widget.show();
	auto *scene = widget.getScene();
	auto *view = widget.getViewport();
	scene->setSceneRect(QRectF(-200, -150, 1000, 700));
	view->centerOn(320, 170);

	const auto find_membership = [&]() -> QGraphicsPathItem * {
		for(auto *item : scene->items())
			if(item->zValue() == -50)
				return dynamic_cast<QGraphicsPathItem *>(item);
		return nullptr;
	};
	QTRY_VERIFY(find_membership());
	auto *edge = find_membership();
	auto *child_view = dynamic_cast<TableView *>(child->getOverlyingObject());
	auto *parent_view = dynamic_cast<TableView *>(parent->getOverlyingObject());
	QVERIFY(child_view);
	QVERIFY(parent_view);
	QCOMPARE(edge->pen(), RelationshipView::mdmLinePen());
	const auto initial_route = scene->moduleMembershipRoute(child_view);
	QCOMPARE(initial_route.size(), size_t(3));
	bool rounded = false;
	for(int i = 0; i < edge->path().elementCount(); ++i)
		rounded |= edge->path().elementAt(i).isCurveTo();
	QVERIFY(rounded);
	const auto old_parent_endpoint = initial_route.front();
	const auto child_bounds = child_view->sceneBoundingRect();
	const auto parent_bounds = parent_view->sceneBoundingRect();
	child_view->setLayoutPosition(QPointF(child_bounds.left(), parent_bounds.top()));
	scene->refreshModuleMemberships();
	const auto straight = scene->moduleMembershipRoute(child_view);
	QCOMPARE(straight.size(), size_t(2));
	QVERIFY(std::abs(straight.front().y() - straight.back().y()) < 0.01);
	child_view->setLayoutPosition(child_bounds.topLeft());
	scene->refreshModuleMemberships();
	const auto start = child_view->pos();
	const auto original = edge->path();
	QString diagnostic;
	const auto visible_endpoint = [&]() {
		const auto path = edge->path();
		if(path.elementCount() < 5 || !edge->boundingRect().contains(path.controlPointRect()))
		{
			diagnostic = QStringLiteral("The membership item's bounding rectangle does not contain its painted path.");
			return false;
		}
		const auto square = path.toSubpathPolygons().last().boundingRect();
		const auto table = child_view->sceneBoundingRect();
		const double distance = std::min({std::abs(square.left() - table.right()), std::abs(square.right() - table.left()),
										  std::abs(square.top() - table.bottom()), std::abs(square.bottom() - table.top())});
		if(distance >= 0.1)
		{
			diagnostic = QStringLiteral("Distance between the square and the table: %1").arg(distance);
			return false;
		}

		const QImage image = view->viewport()->grab().toImage();
		const auto marked_area = view->mapFromScene(square.adjusted(-1, -1, 1, 1)).boundingRect();
		const auto ratio = image.devicePixelRatio();
		const auto pixels = QRectF(QPointF(marked_area.topLeft()) * ratio, QSizeF(marked_area.size()) * ratio)
							.toAlignedRect().intersected(image.rect());
		const auto pen_color = edge->pen().color();
		int painted_pixels = 0;
		for(int y = pixels.top(); y <= pixels.bottom(); ++y)
			for(int x = pixels.left(); x <= pixels.right(); ++x)
			{
				const auto color = image.pixelColor(x, y);
				if(std::abs(color.red() - pen_color.red()) + std::abs(color.green() - pen_color.green()) +
						std::abs(color.blue() - pen_color.blue()) < 72)
					++painted_pixels;
			}
		diagnostic = QStringLiteral("Painted pixels at square: %1").arg(painted_pixels);
		return painted_pixels > 8;
	};
	QVERIFY2(visible_endpoint(), qPrintable(diagnostic));
	const bool saved_grid = ObjectsScene::isAlignObjectsToGrid();
	const auto restore_grid = qScopeGuard([&]() { ObjectsScene::setAlignObjectsToGrid(saved_grid); });
	ObjectsScene::setAlignObjectsToGrid(true);
	const auto before_move_bounds = child_view->sceneBoundingRect();
	const auto before_move_endpoint = scene->moduleMembershipRoute(child_view).back();
	const auto before_move_side = RelationshipView::anchorAt(before_move_bounds, before_move_endpoint).side;
	const auto press = view->mapFromScene(child_view->sceneBoundingRect().center());
	const auto drop = press + QPoint(100, 54);
	const auto history_before_move = widget.getOperationList()->getCurrentIndex();
	const QSignalSpy move_events(scene, &ObjectsScene::s_objectsMoved);
	const QSignalSpy area_selection(scene, &ObjectsScene::s_objectsSelectedInRange);
	const bool saved_range_trigger = scene->isRangeSelectionTriggerInverted();
	const auto restore_range_trigger = qScopeGuard([&]() { ObjectsScene::setInvertRangeSelectionTrigger(saved_range_trigger); });
	ObjectsScene::setInvertRangeSelectionTrigger(true);
	scene->clearSelection();
	const auto area_visible = [&]() {
		const auto items = scene->items();
		return std::any_of(items.cbegin(), items.cend(), [](const auto *item) {
			return !item->parentItem() && item->zValue() == 100 && item->isVisible() && dynamic_cast<const QGraphicsPolygonItem *>(item);
		});
	};
	QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, press);
	QVERIFY(!area_visible());
	QTest::mouseMove(view->viewport(), drop);
	QTRY_VERIFY(child_view->pos() != start && edge->path() != original);
	QVERIFY(!child_view->isSelected());
	QVERIFY(!area_visible());
	QTRY_VERIFY2(visible_endpoint(), qPrintable(diagnostic));
	QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, drop);
	QVERIFY(scene->selectedItems().isEmpty());
	QVERIFY(area_selection.isEmpty());
	ObjectsScene::setInvertRangeSelectionTrigger(saved_range_trigger);
	QTRY_VERIFY2(visible_endpoint(), qPrintable(diagnostic));
	QCOMPARE(child_view->pos(), ObjectsScene::alignPointToGrid(child_view->pos()));
	QVERIFY2(!move_events.isEmpty(), qPrintable(QStringLiteral("selected=%1, grabber=%2, history=%3")
			.arg(child_view->isSelected()).arg(scene->mouseGrabberItem() != nullptr).arg(widget.getOperationList()->getCurrentIndex())));
	QVERIFY(QLineF(scene->moduleMembershipRoute(child_view).front(), old_parent_endpoint).length() < 0.01);
	QVERIFY(child->getDiagramLayout().anchors[0].side != DiagramSide::Automatic);
	const auto moved_bounds = child_view->sceneBoundingRect();
	const auto moved_anchor = RelationshipView::anchorOnSide(moved_bounds, before_move_side,
													before_move_endpoint + moved_bounds.topLeft() - before_move_bounds.topLeft(), true);
	QVERIFY(child->getDiagramLayout().anchors[1] == moved_anchor);
	QVERIFY(scene->moduleMembershipRoute(child_view).size() > 2);
	QVERIFY(widget.getOperationList()->getCurrentIndex() > history_before_move);
	const auto moved = child_view->pos();
	widget.getOperationList()->undoOperation();
	QCOMPARE(widget.getOperationList()->getCurrentIndex(), history_before_move);
	QCOMPARE(child->getPosition(), start);
	QCOMPARE(child_view->pos(), start);
	QVERIFY(child->getDiagramLayout().isEmpty());
	widget.getOperationList()->redoOperation();
	QCOMPARE(child_view->pos(), moved);
	QTRY_VERIFY2(visible_endpoint(), qPrintable(diagnostic));

	const auto square = edge->path().toSubpathPolygons().last().boundingRect();
	const auto bounds = child_view->sceneBoundingRect();
	const auto anchor_start = view->mapFromScene(square.center());
	const double anchor_offset = square.center().y() < bounds.center().y() ? 0.8 : 0.2;
	const auto anchor_end = view->mapFromScene(QPointF(bounds.left(), bounds.top() + anchor_offset * bounds.height()));
	QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, anchor_start);
	QTest::mouseMove(view->viewport(), anchor_end);
	QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, anchor_end);
	QCOMPARE(child->getDiagramLayout().anchors[1].side, DiagramSide::Left);
	QVERIFY(child->getDiagramLayout().anchors[0].side != DiagramSide::Automatic);
	const auto anchored = RelationshipView::anchorGeometry(bounds, child->getDiagramLayout().anchors[1]).first;
	QVERIFY(std::abs(anchored.y() - ObjectsScene::alignPointToGrid(anchored).y()) < 0.01);
	QTRY_VERIFY2(visible_endpoint(), qPrintable(diagnostic));

	child_view->setSelected(true);
	const auto fixed_endpoint = scene->moduleMembershipRoute(child_view).front();
	const auto resized_endpoint = scene->moduleMembershipRoute(child_view).back();
	const auto original_bounds = child_view->sceneBoundingRect();
	const struct { int x_sign; int y_sign; Qt::CursorShape cursor; } handles[] = {
		{-1, -1, Qt::SizeFDiagCursor}, {0, -1, Qt::SizeVerCursor}, {1, -1, Qt::SizeBDiagCursor},
		{-1, 0, Qt::SizeHorCursor}, {1, 0, Qt::SizeHorCursor},
		{-1, 1, Qt::SizeBDiagCursor}, {0, 1, Qt::SizeVerCursor}, {1, 1, Qt::SizeFDiagCursor}
	};
	for(const auto &handle : handles)
	{
		// The outer band avoids footer controls. On vertical edges use the inner band beside the line endpoint.
		const double inset = handle.y_sign ? -2 : 5;
		const double x = handle.x_sign == 0 ? original_bounds.center().x() :
					 handle.x_sign < 0 ? original_bounds.left() + inset : original_bounds.right() - inset;
		const double y = handle.y_sign == 0 ? original_bounds.center().y() :
					 handle.y_sign < 0 ? original_bounds.top() + inset : original_bounds.bottom() - inset;
		const auto midpoint = view->mapFromScene(QPointF(x, y));
		auto resize_start = midpoint;
		for(const int offset : {0, -5, 5, -10, 10, -15, 15})
		{
			// A line endpoint can share a table edge. Select a resize point beside it.
			resize_start = midpoint + QPoint(handle.x_sign == 0 ? offset : 0, handle.y_sign == 0 ? offset : 0);
			QMouseEvent hover(QEvent::MouseMove, resize_start, view->viewport()->mapToGlobal(resize_start),
							  Qt::NoButton, Qt::NoButton, Qt::NoModifier);
			QApplication::sendEvent(view->viewport(), &hover);
			if(view->viewport()->cursor().shape() == handle.cursor)
				break;
		}
		const auto resize_end = resize_start + QPoint(36 * handle.x_sign, 29 * handle.y_sign);
		QCOMPARE(view->viewport()->cursor().shape(), handle.cursor);
		QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, resize_start);
		QTest::mouseMove(view->viewport(), resize_end);
		QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, resize_end);
		const auto resized = child_view->sceneBoundingRect();
		const auto geometry = QStringLiteral("Handle (%1, %2) initial (%3, %4, %5, %6) resized (%7, %8, %9, %10)")
			.arg(handle.x_sign).arg(handle.y_sign)
			.arg(original_bounds.x()).arg(original_bounds.y()).arg(original_bounds.width()).arg(original_bounds.height())
			.arg(resized.x()).arg(resized.y()).arg(resized.width()).arg(resized.height());
		QCOMPARE(resized.width() > original_bounds.width(), handle.x_sign != 0);
		QCOMPARE(resized.height() > original_bounds.height(), handle.y_sign != 0);
		if(handle.x_sign <= 0)
			QVERIFY2(std::abs(resized.right() - original_bounds.right()) < 0.1, qPrintable(geometry));
		if(handle.x_sign >= 0)
			QVERIFY(std::abs(resized.left() - original_bounds.left()) < 0.1);
		if(handle.y_sign <= 0)
			QVERIFY(std::abs(resized.bottom() - original_bounds.bottom()) < 0.1);
		if(handle.y_sign >= 0)
			QVERIFY(std::abs(resized.top() - original_bounds.top()) < 0.1);
		const QPointF moving_edge(handle.x_sign < 0 ? resized.left() : resized.right(),
								  handle.y_sign < 0 ? resized.top() : resized.bottom());
		const auto grid = ObjectsScene::alignPointToGrid(moving_edge);
		if(handle.x_sign)
			QVERIFY(std::abs(grid.x() - moving_edge.x()) < 0.1);
		if(handle.y_sign)
			QVERIFY(std::abs(grid.y() - moving_edge.y()) < 0.1);
		QVERIFY(QLineF(scene->moduleMembershipRoute(child_view).front(), fixed_endpoint).length() < 0.01);
		const auto expected_anchor = RelationshipView::anchorOnSide(resized, DiagramSide::Left, resized_endpoint, true);
		QVERIFY(child->getDiagramLayout().anchors[1] == expected_anchor);
		if(&handle != &handles[7])
		{
			widget.getOperationList()->undoOperation();
			QCOMPARE(child_view->sceneBoundingRect(), original_bounds);
			QCOMPARE(child->getDiagramLayout().anchors[1].side, DiagramSide::Left);
		}
	}
	QTRY_VERIFY2(visible_endpoint(), qPrintable(diagnostic));

	ObjectsScene::setAlignObjectsToGrid(false);
	const auto membership_route = scene->moduleMembershipRoute(child_view);
	QVERIFY(membership_route.size() >= 2);
	QLineF longest;
	for(size_t idx = 1; idx < membership_route.size(); ++idx)
	{
		const QLineF segment(membership_route[idx - 1], membership_route[idx]);
		if(segment.length() > longest.length())
			longest = segment;
	}
	const auto route_start = view->mapFromScene(longest.center());
	const auto route_end = route_start + QPoint(38, -25);
	QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, route_start);
	QTest::mouseMove(view->viewport(), route_end);
	QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, route_end);
	QVERIFY(child->getDiagramLayout().route.size() >= 2);
	QTRY_VERIFY2(visible_endpoint(), qPrintable(diagnostic));

	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const auto file = temporary.filePath("layout.dbm");
	widget.saveModel(file);
	DatabaseModel loaded;
	loaded.createSystemObjects(false);
	loaded.loadModel(file);
	auto *restored = loaded.getTable("public.crm_customer");
	QVERIFY(restored);
	QCOMPARE(restored->getDiagramLayout().table_size, child->getDiagramLayout().table_size);
	QVERIFY(restored->getDiagramLayout().anchors == child->getDiagramLayout().anchors);
	QVERIFY(restored->getDiagramLayout().route == child->getDiagramLayout().route);
	QVERIFY(restored->getDiagramLayout().route_snapshot);
	QCOMPARE(restored->getDiagramLayout().route_snapshot->points, scene->moduleMembershipRoute(child_view));
	verifyUpstreamMdmExport(file, false);

	QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::ControlModifier, route_end);
	QVERIFY(child->getDiagramLayout().route.empty());
	QCOMPARE(child->getDiagramLayout().anchors[1].side, DiagramSide::Automatic);
	QCOMPARE(child->getDiagramLayout().table_size, restored->getDiagramLayout().table_size);

	// A straight route must stay possible when the child moves below the parent.
	auto layout = child->getDiagramLayout();
	layout.anchors[0] = {DiagramSide::Right, 0.5};
	child->setDiagramLayout(layout);
	scene->refreshModuleMemberships();
	const auto current_child = child_view->sceneBoundingRect();
	const auto current_parent = parent_view->sceneBoundingRect();
	const auto aligned_start = view->mapFromScene(current_child.center());
	const auto aligned_end = view->mapFromScene(QPointF(current_parent.center().x(), current_child.center().y()));
	QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, aligned_start);
	QTest::mouseMove(view->viewport(), aligned_end);
	QCOMPARE(child->getDiagramLayout().anchors[0].side, DiagramSide::Bottom);
	QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, aligned_end);
	QCOMPARE(child->getDiagramLayout().anchors[0].side, DiagramSide::Bottom);
	QCOMPARE(scene->moduleMembershipRoute(child_view).size(), size_t(2));
	widget.getOperationList()->undoOperation();
	QCOMPARE(child_view->sceneBoundingRect(), current_child);
	QCOMPARE(child->getDiagramLayout().anchors[0].side, DiagramSide::Right);
}

void ModelWidgetTest::mdmRoutingMovesAcrossTableSidesWithFewestBends()
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	const auto add_table = [&](const QString &name, const QPointF &position, const QSizeF &size) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model->getObject("public", ObjectType::Schema));
		table->setPosition(position);
		DiagramLayout layout;
		layout.table_size = size;
		table->setDiagramLayout(layout);
		model->addTable(table);
		return dynamic_cast<TableView *>(table->getOverlyingObject());
	};
	auto *left = add_table("route_left", {0, 0}, {180, 360});
	auto *right = add_table("route_right", {400, 70}, {200, 170});
	QVERIFY(left && right);
	const auto stubs = RelationshipView::mdmRouteClearance(false);
	const auto automatic = RelationshipView::routeMdmLink(left, right, {}, stubs);
	QCOMPARE(automatic.points.size(), size_t(2));
	QCOMPARE(automatic.directions[0], QPointF(1, 0));
	QCOMPARE(automatic.directions[1], QPointF(-1, 0));

	const auto left_bounds = left->sceneBoundingRect(), right_bounds = right->sceneBoundingRect();
	const auto drag_point = QPointF((left_bounds.right() + right_bounds.left()) / 2, left_bounds.bottom() + 100);
	const auto whole = RelationshipView::routeMdmLink(left, right, {}, stubs, drag_point);
	QCOMPARE(whole.points.size(), size_t(4));
	QCOMPARE(whole.directions[0], QPointF(0, 1));
	QCOMPARE(whole.directions[1], QPointF(0, 1));
	QVERIFY(std::abs(whole.points[1].y() - drag_point.y()) < 0.01);
	QVERIFY(std::abs(whole.points[2].y() - drag_point.y()) < 0.01);

	const bool grid_alignment = ObjectsScene::isAlignObjectsToGrid();
	const auto restore_grid = qScopeGuard([&]() { ObjectsScene::setAlignObjectsToGrid(grid_alignment); });
	ObjectsScene::setAlignObjectsToGrid(false);
	const std::array<QPointF, 2> start {QPointF(left_bounds.right(), 110), QPointF(right_bounds.left(), 180)};
	const QPointF delta(20, 12);
	const QPointF grabbed((left_bounds.right() + right_bounds.left()) / 2, 145);
	const auto bent = RelationshipView::routeMdmLink(left, right, {}, stubs, grabbed + delta,
			{DiagramAnchor{DiagramSide::Right}, DiagramAnchor{DiagramSide::Left}},
			std::array<QPointF, 2>{start[0] + delta, start[1] + delta});
	QVERIFY(bent.unobstructed);
	QCOMPARE(bent.points.size(), size_t(4));
	QVERIFY(std::abs(bent.points.front().y() - (start[0].y() + delta.y())) < 0.01);
	QVERIFY(std::abs(bent.points.back().y() - (start[1].y() + delta.y())) < 0.01);

	const QRectF small_table(0, 0, 55, 40);
	for(const auto corner : {small_table.topLeft(), small_table.topRight(), small_table.bottomLeft(), small_table.bottomRight()})
	{
		const auto anchor = RelationshipView::anchorAt(small_table, corner);
		const auto position = RelationshipView::anchorGeometry(small_table, anchor).first;
		QVERIFY(QLineF(corner, position).length() > RoundedRectItem::DefaultRadius);
	}
	const auto grid = ObjectsScene::getGridSize();
	const QRectF normal_table(0, 0, 8 * grid, 8 * grid);
	const QRectF large_table(0, 0, 160 * grid, 120 * grid);
	const auto corner_distance = [](const QRectF &bounds, DiagramSide side, bool snap) {
		const auto corner = side == DiagramSide::Right || side == DiagramSide::Bottom ? bounds.bottomRight() : bounds.topLeft();
		const auto anchor = RelationshipView::anchorOnSide(bounds, side, corner, snap);
		return QLineF(corner, RelationshipView::anchorGeometry(bounds, anchor).first).length();
	};
	for(const auto side : {DiagramSide::Left, DiagramSide::Top, DiagramSide::Right, DiagramSide::Bottom})
		for(bool snap : {false, true})
			QVERIFY(std::abs(corner_distance(normal_table, side, snap) - corner_distance(large_table, side, snap)) < 0.01);

	DiagramLayout pinned;
	pinned.anchors[1] = {DiagramSide::Bottom, 0.2};
	const auto single = RelationshipView::routeMdmLink(left, right, pinned, stubs, {},
													  {DiagramAnchor{DiagramSide::Right, 0.5}, DiagramAnchor{}});
	QCOMPARE(single.points.size(), size_t(3));
	QCOMPARE(single.directions[0], QPointF(1, 0));
	QCOMPARE(single.directions[1], QPointF(0, 1));
	QCOMPARE(single.points.back(), RelationshipView::anchorGeometry(right_bounds, pinned.anchors[1]).first);
	QVERIFY(single.points.front().y() > right_bounds.bottom());

	const std::array<DiagramAnchor, 2> stationary {DiagramAnchor{}, {DiagramSide::Left, 0.3}};
	const auto retained = RelationshipView::anchorsAfterMdmTableChange(left, right, stationary, false);
	QVERIFY(retained == stationary);

	left->setLayoutPosition({0, right_bounds.center().y()});
	const auto slid = RelationshipView::anchorsAfterMdmTableChange(left, right, stationary, false);
	QCOMPARE(slid[1].side, DiagramSide::Left);
	QVERIFY(slid[1].offset > stationary[1].offset);
	DiagramLayout after_sliding;
	after_sliding.anchors = slid;
	QCOMPARE(RelationshipView::routeMdmLink(left, right, after_sliding, stubs).points.size(), size_t(2));

	left->setLayoutPosition({right_bounds.left() + 20, right_bounds.bottom() + 140});
	const auto changed_edge = RelationshipView::anchorsAfterMdmTableChange(left, right, stationary, false);
	QCOMPARE(changed_edge[1].side, DiagramSide::Bottom);
	DiagramLayout after_changing_edge;
	after_changing_edge.anchors = changed_edge;
	QCOMPARE(RelationshipView::routeMdmLink(left, right, after_changing_edge, stubs).points.size(), size_t(2));

	left->setLayoutPosition({0, 500});
	const std::array<DiagramAnchor, 2> old_bend {{ {DiagramSide::Right, 0.65}, {DiagramSide::Left, 0.3} }};
	const auto kept = RelationshipView::anchorsAfterMdmTableChange(left, right, stationary, false, nullptr, old_bend);
	QVERIFY(kept == old_bend);
	DiagramLayout preserved_bend;
	preserved_bend.anchors = kept;
	QVERIFY(RelationshipView::routeMdmLink(left, right, preserved_bend, stubs).points.size() > 2);

	ObjectsScene::setAlignObjectsToGrid(true);
	left->setLayoutPosition({0, 15});
	const auto straightened = RelationshipView::anchorsAfterMdmTableChange(left, right, stationary, false, nullptr, old_bend);
	DiagramLayout straight_layout;
	straight_layout.anchors = straightened;
	const auto straightened_route = RelationshipView::routeMdmLink(left, right, straight_layout, stubs);
	QCOMPARE(straightened_route.points.size(), size_t(2));
	for(const auto &point : straightened_route.points)
		QVERIFY(std::abs(point.y() - ObjectsScene::alignPointToGrid(point).y()) < 0.01);
}

void ModelWidgetTest::mdmRoutingUsesFreeLanesAndAvoidsTables() try
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	const bool grid_alignment = ObjectsScene::isAlignObjectsToGrid();
	const auto restore_grid = qScopeGuard([&]() { ObjectsScene::setAlignObjectsToGrid(grid_alignment); });
	ObjectsScene::setAlignObjectsToGrid(false);
	const auto add_module = [&](const QString &name, const QString &key_name, const QPointF &position, const QSizeF &size) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model->getObject("public", ObjectType::Schema));
		table->setPosition(position);
		DiagramLayout layout;
		layout.table_size = size;
		table->setDiagramLayout(layout);
		auto *column = new Column;
		column->setName(key_name);
		column->setType(PgSqlType("integer"));
		table->addColumn(column);
		auto *key = new Constraint;
		key->setName("pk_" + key_name);
		key->setConstraintType(ConstraintType::PrimaryKey);
		key->addColumn(column, Constraint::SourceCols);
		table->addConstraint(key);
		model->addTable(table);
		return table;
	};
	auto *source = add_module("order", "ord_", {0, 0}, {180, 400});
	auto *target = add_module("customer", "cus_", {650, 0}, {180, 400});
	auto *blocker = add_module("product", "prd_", {300, 150}, {160, 100});
	auto *source_view = static_cast<TableView *>(source->getOverlyingObject());
	auto *target_view = static_cast<TableView *>(target->getOverlyingObject());
	const auto obstacle = static_cast<TableView *>(blocker->getOverlyingObject())->sceneBoundingRect();
	const auto add_link = [&](const QString &role) -> RelationshipView * {
		auto *column = new Column;
		column->setName("cus_" + role);
		column->setType(PgSqlType("integer"));
		source->addColumn(column);
		auto *fk = new Constraint;
		fk->setName("ord_cus_" + role);
		fk->setConstraintType(ConstraintType::ForeignKey);
		fk->setReferencedTable(target);
		fk->addColumn(column, Constraint::SourceCols);
		fk->addColumn(target->getPrimaryKey()->getColumn(0, Constraint::SourceCols), Constraint::ReferencedCols);
		source->addConstraint(fk);
		model->updateTableFKRelationships(source);
		auto *relation = model->getRelationship(source, target, fk);
		return relation ? dynamic_cast<RelationshipView *>(relation->getOverlyingObject()) : nullptr;
	};

	std::vector<RelationshipView *> views;
	std::vector<std::vector<QPointF>> original_routes;
	for(const auto &role : {QStringLiteral("billing"), QStringLiteral("shipping"), QStringLiteral("alternate")})
	{
		auto *view = add_link(role);
		QVERIFY(view && view->isMdmRouted());
		views.push_back(view);
		const auto route = view->getDiagramRoute();
		QCOMPARE(route.size(), size_t(2));
		QVERIFY(route.front().y() < obstacle.top() || route.front().y() > obstacle.bottom());
		for(const auto &other : original_routes)
		{
			QVERIFY(QLineF(route.front(), other.front()).length() >= 15);
			QVERIFY(QLineF(route.back(), other.back()).length() >= 15);
		}
		original_routes.push_back(route);
	}
	for(size_t i = 0; i < views.size(); ++i)
		QCOMPARE(views[i]->getDiagramRoute(), original_routes[i]);

	source_view->setLayoutPosition({652.123456789, -603.312345678});
	for(auto *view : views)
		view->invalidateRoute();
	for(size_t i = 0; i < views.size(); ++i)
	{
		const auto route = views[i]->getDiagramRoute();
		QCOMPARE(route.size(), size_t(2));
		QCOMPARE(route.front().x(), route.back().x());
		QCOMPARE(route.front().y(), source_view->sceneBoundingRect().bottom());
		QCOMPARE(route.back().y(), target_view->sceneBoundingRect().top());
		for(size_t j = 0; j < i; ++j)
			QVERIFY(QLineF(route.front(), views[j]->getDiagramRoute().front()).length() >= 15);
	}

	const auto occupied = views.front()->getDiagramRoute();
	const auto routed = RelationshipView::routeMdmLink(source_view, target_view, {}, RelationshipView::mdmRouteClearance(false),
													  (occupied.front() + occupied.back()) / 2, {},
													  std::array<QPointF, 2>{occupied.front(), occupied.back()},
													  views.back()->getUnderlyingObject());
	QVERIFY(routed.unobstructed);
	QCOMPARE(routed.conflicts, size_t(0));
	QVERIFY(routed.points.front() != occupied.front());
	QVERIFY(routed.points.back() != occupied.back());

	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("parallelRoutes.dbm");
	std::vector<std::vector<QPointF>> moved_routes;
	for(auto *view : views)
		moved_routes.push_back(view->getDiagramRoute());
	// Parallel FK records can be loaded in a different order from their constraints.
	struct XmlRelationshipOrder : BaseRelationship
	{
		using BaseObject::swapObjectsIds;
	};
	XmlRelationshipOrder::swapObjectsIds(views.front()->getUnderlyingObject(), views.back()->getUnderlyingObject(), false);
	widget.saveModel(filename);
	MainWindow window;
	window.initMainWindow();
	auto *align_grid = window.findChild<QAction *>("action_align_grid");
	QVERIFY(align_grid);
	align_grid->setChecked(true);
	ObjectsScene::setAlignObjectsToGrid(true);
	QVERIFY(source->getPosition() != ObjectsScene::alignPointToGrid(source->getPosition()));
	window.addModel(filename);
	QVERIFY(window.getCurrentModel());
	auto *loaded = window.getCurrentModel()->getDatabaseModel();
	auto *loaded_source = loaded->getTable(source->getSignature());
	auto *loaded_target = loaded->getTable(target->getSignature());
	QVERIFY(loaded_source && loaded_target);
	QCOMPARE(loaded_source->getPosition(), source->getPosition());
	QCOMPARE(loaded_target->getPosition(), target->getPosition());
	for(size_t i = 0; i < views.size(); ++i)
	{
		auto *original = views[i]->getUnderlyingObject();
		auto *fk = loaded_source->getConstraint(original->getReferenceForeignKey()->getName());
		QVERIFY(fk);
		auto *restored = loaded->getRelationship(loaded_source, loaded_target, fk);
		QVERIFY(restored && restored->getDiagramLayout().route_snapshot);
		QCOMPARE(restored->getName(), original->getName());
		QVERIFY(restored->getDiagramLayout().route.empty());
		auto *view = dynamic_cast<RelationshipView *>(restored->getOverlyingObject());
		QVERIFY(view);
		QCOMPARE(view->getDiagramRoute(), moved_routes[i]);
		view->invalidateRoute();
		QCOMPARE(view->getDiagramRoute(), moved_routes[i]);
	}
}
catch(Exception &error)
{
	QFAIL(qPrintable(error.getExceptionsText()));
}

void ModelWidgetTest::foldsMdmCatalogsAndTogglesLanguageExtensions()
try
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	auto *operations = widget.getOperationList();
	model->createSystemObjects(true);
	auto *schema = model->getObject("public", ObjectType::Schema);
	auto *audit_function = new Function;
	audit_function->setName("catalogAudit");
	audit_function->setSchema(schema);
	audit_function->setLanguage(model->getObject(DefaultLanguages::PlPgsql, ObjectType::Language));
	audit_function->setReturnType(PgSqlType("trigger"));
	audit_function->setFunctionSource("BEGIN RETURN NEW; END;");
	model->addFunction(audit_function);
	auto owner_sequence_template = std::make_unique<Sequence>();
	auto catalog_sequence_template = std::make_unique<Sequence>();
	auto catalog_extension_sequence_template = std::make_unique<Sequence>();
	const auto add_module = [&](const QString &name, const QString &id, const QString &key_type, const QPointF &position) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(schema);
		table->setPosition(position);
		auto *column = new Column;
		column->setName(id + "_");
		column->setType(PgSqlType(key_type));
		table->addColumn(column);
		auto *key = new Constraint;
		key->setName(column->getName());
		key->setConstraintType(ConstraintType::PrimaryKey);
		key->addColumn(column, Constraint::SourceCols);
		table->addConstraint(key);
		model->addTable(table);
		return table;
	};
	const auto add_column = [](Table *table, const QString &name, const QString &type, bool mandatory = false) {
		auto *column = new Column;
		column->setName(name);
		column->setType(PgSqlType::parseString(type));
		column->setNotNull(mandatory);
		table->addColumn(column);
		table->setModified(true);
		return column;
	};
	const auto add_link = [&](Table *owner, Table *target, const QString &label, bool mandatory, Mdm::Kind kind = Mdm::Kind::Descriptive) {
		const auto target_module = Mdm::describe(target);
		auto *column = new Column;
		column->setName(Mdm::foreignKeyColumn(target_module->key->getName(), kind, label));
		column->setType(target_module->key->getType());
		column->setNotNull(mandatory);
		owner->addColumn(column);
		auto *fk = new Constraint;
		fk->setName(Mdm::foreignKeyConstraintName(Mdm::describe(owner)->fullMnemonic(), column->getName()));
		fk->setConstraintType(ConstraintType::ForeignKey);
		fk->setReferencedTable(target);
		fk->addColumn(column, Constraint::SourceCols);
		fk->addColumn(target_module->key, Constraint::ReferencedCols);
		if(kind == Mdm::Kind::Ownership)
			fk->setActionType(ActionType(ActionType::Cascade), Constraint::DeleteAction);
		owner->addConstraint(fk);
		auto *index = new Index;
		index->setName(Mdm::foreignKeyIndexName(fk->getName()));
		index->setIndexingType(IndexingType(IndexingType::Btree));
		index->addIndexElement(column, nullptr, nullptr, false, true, false);
		owner->addIndex(index);
		model->updateTableFKRelationships(owner);
		owner->setModified(true);
		return model->getRelationship(owner, target, fk);
	};
	auto *project = add_module("project", "prj", "bigint", {60, 15});
	auto *owner = add_module("prj_document", "prjdoc", "bigint", {60, 120});
	auto *dictionary = add_module("prjdoc_status_d", "prjdocsts", "integer", {480, 120});
	auto *enumeration = add_module("prjdoc_format_e", "prjdocfmt", "smallint", {490, 310});
	auto *consumer = add_module("report", "rep", "bigint", {65, 390});
	auto *actor = add_module("std_user", "stdusr", "bigint", {950, 690});
	add_column(dictionary, "name", "varchar(120)", true);
	add_column(dictionary, "description", "varchar(2000)");
	add_column(dictionary, "ordinal", "integer", true);
	add_column(dictionary, "activeFlag", "boolean", true);
	add_column(dictionary, "createdDati", "timestamptz", true);
	add_column(enumeration, "label", "varchar(60)", true);
	add_column(owner, "title", "varchar(60)", true);
	add_column(owner, "summary", "text");
	auto *ownership = add_link(owner, project, {}, true, Mdm::Kind::Ownership);
	auto *descriptive = add_link(owner, dictionary, "current", true);
	auto *enum_link = add_link(owner, enumeration, {}, false);
	auto *reference = add_link(consumer, dictionary, "external", false);
	auto *audit = add_link(dictionary, actor, "created", true, Mdm::Kind::Reference);
	QVERIFY(ownership && descriptive && enum_link && reference && audit);
	auto *descriptive_view = static_cast<RelationshipView *>(descriptive->getOverlyingObject());
	auto *reference_view = static_cast<RelationshipView *>(reference->getOverlyingObject());
	auto *owner_view = static_cast<TableView *>(owner->getOverlyingObject());
	auto *dictionary_view = static_cast<TableView *>(dictionary->getOverlyingObject());
	auto *enum_view = static_cast<TableView *>(enumeration->getOverlyingObject());

	widget.resize(1100, 770);
	widget.show();
	auto *scene = widget.getScene();
	auto *viewport = widget.getViewport();
	scene->setSceneRect(QRectF(-100, -100, 1100, 950));
	viewport->centerOn(320, 320);
	scene->refreshModuleMemberships();
	QCoreApplication::processEvents();
	const auto find_row = [scene](TableView *table, const QString &name) -> TableObjectView * {
		for(auto *item : scene->items())
			if(auto *row = dynamic_cast<TableObjectView *>(item); row && row->topLevelItem() == table && row->isVisible())
			{
				auto *label = static_cast<QGraphicsSimpleTextItem *>(row->getChildObject(TableObjectView::NameLabel));
				if(label->text() == name)
					return row;
			}
		return nullptr;
	};
	const auto find_control = [viewport](TableView *table, const auto &hit) -> std::optional<QPoint> {
		const auto bounds = table->sceneBoundingRect();
		for(double y = bounds.top() + 3; y < bounds.bottom() - 3; y += 2)
			for(double x = bounds.left() + 3; x < bounds.right() - 3; x += 2)
			{
				const auto point = viewport->mapFromScene(QPointF(x, y));
				if(viewport->viewport()->rect().contains(point) && hit(viewport->mapToScene(point)))
					return point;
			}
		return {};
	};
	const auto click_control = [&](TableView *table, const auto &hit) {
		const auto point = find_control(table, hit);
		if(!point)
			return false;
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, *point);
		return true;
	};
	const auto click_fold = [&](TableView *table) {
		return click_control(table, [table](const QPointF &point) { return table->catalogControlAt(point).catalog == table; });
	};
	const auto click_translation = [&]() {
		return click_control(owner_view, [owner_view](const QPointF &point) { return owner_view->translationControlAt(point); });
	};
	QString deletion_error;
	const auto delete_selection = [&]() {
		int dialogs = 0;
		deletion_error.clear();
		QTimer timer;
		QObject::connect(&timer, &QTimer::timeout, [&]() {
			if(auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
			{
				++dialogs;
				if(dialogs > 1)
					if(auto *label = dialog->findChild<QLabel *>("msg_lbl"))
						deletion_error = label->text();
				dialog->accept();
			}
		});
		timer.start(20);
		QMetaObject::invokeMethod(&widget, "removeObjects", Qt::DirectConnection, Q_ARG(bool, false));
		return dialogs;
	};
	const auto choose_translations = [&](const auto &click, const QStringList &before, const QStringList &after) {
		bool applied = false;
		QStringList checked;
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form)
				return;
			auto *fields = form->findChild<QListWidget *>("mdm_translated_columns");
			if(!fields)
			{
				form->reject();
				return;
			}
			for(int i = 0; i < fields->count(); ++i)
			{
				auto *item = fields->item(i);
				const auto name = item->data(Qt::UserRole).toString();
				if(item->checkState() == Qt::Checked)
					checked << name;
				item->setCheckState(after.contains(name) ? Qt::Checked : Qt::Unchecked);
			}
			QCOMPARE(form->findChild<QPushButton *>("mdm_remove_language_extension") != nullptr, !before.isEmpty());
			form->findChild<QPlainTextEdit *>("mdm_table_description")->setPlainText(
									after.contains("summary") ? "Translated summary" : "Translated fields");
			auto *button = form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
			if(button)
				button->click();
			applied = form->result() == QDialog::Accepted;
			if(!applied)
				form->reject();
		});
		const bool clicked = click();
		return clicked && applied && checked == before;
	};

	QVERIFY(dictionary_view->isVisible());
	QVERIFY(find_row(dictionary_view, "name"));
	QVERIFY(!find_row(dictionary_view, "createdDati"));
	QVERIFY(find_row(enum_view, "label"));
	const auto footer_catalog = find_control(dictionary_view, [&](const QPointF &point) {
		return dictionary_view->catalogControlAt(point).catalog == dictionary_view;
	});
	const auto dictionary_translation = find_control(dictionary_view, [&](const QPointF &point) {
		return dictionary_view->translationControlAt(point);
	});
	QVERIFY(footer_catalog && dictionary_translation);
	QCOMPARE(footer_catalog->y(), dictionary_translation->y());
	QVERIFY(footer_catalog->x() < dictionary_translation->x());
	QVERIFY(find_control(enum_view, [&](const QPointF &point) { return enum_view->translationControlAt(point); }));
	QVERIFY(!Mdm::languageExtensionOf(dictionary));
	QVERIFY(choose_translations([&]() {
		return click_control(dictionary_view, [dictionary_view](const QPointF &point) { return dictionary_view->translationControlAt(point); });
	}, {}, {"name"}));
	QVERIFY(Mdm::languageExtensionOf(dictionary)->getColumn("name"));
	auto *extra = add_column(enumeration, "customValue", "integer");
	scene->refreshModuleMemberships();
	QVERIFY(!enum_view->isCatalogFoldable());
	enumeration->removeObject(extra);
	delete extra;
	enumeration->setModified(true);
	scene->refreshModuleMemberships();
	QVERIFY(enum_view->isCatalogFoldable());
	const auto original_dictionary_offset = dictionary_view->scenePos() - owner_view->scenePos();
	QVERIFY(click_fold(dictionary_view));
	QVERIFY(!dictionary_view->isVisible());
	QCOMPARE(dictionary_view->catalogParent(), owner_view);
	QVERIFY(!descriptive_view->isVisible());
	QVERIFY(reference_view->isVisible());
	QCOMPARE(reference_view->getDiagramTable(BaseRelationship::DstTable), owner_view);
	QCOMPARE(reference->getTable(BaseRelationship::DstTable), dictionary);
	auto *row = find_row(owner_view, "status.current");
	QVERIFY(row && row->isInlineCatalogRow());
	QVERIFY(dynamic_cast<QGraphicsEllipseItem *>(row->getChildObject(TableObjectView::ObjDescriptor)));
	QVERIFY(click_control(owner_view, [=](const QPointF &point) { return owner_view->catalogControlAt(point).relationship == descriptive; }));
	QTRY_VERIFY(!Mdm::describeLink(descriptive)->mandatory);
	operations->undoOperation();
	QVERIFY(Mdm::describeLink(descriptive)->mandatory);
	QVERIFY(click_fold(enum_view));
	QVERIFY(!enum_view->isVisible());
	QVERIFY(find_row(owner_view, "format"));
	for(const auto &[catalog, label] : {std::pair{dictionary, QStringLiteral("status.current")}, {enumeration, QStringLiteral("format")}})
	{
		auto *catalog_row = find_row(owner_view, label);
		QVERIFY(catalog_row);
		auto *name_item = catalog_row->getChildObject(TableObjectView::NameLabel);
		const auto hit = viewport->mapFromScene(catalog_row->mapToScene(name_item->boundingRect().center() + name_item->pos()));
		QVERIFY(viewport->viewport()->rect().contains(hit));
		bool opened_table = false;
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form)
				return;
			const auto close = qScopeGuard([&]() { form->reject(); });
			QVERIFY(form->findChild<QWidget *>("mdm_standard_columns_tab"));
			auto *name = form->findChild<QLineEdit *>("name_edt");
			QVERIFY(name);
			QCOMPARE(name->text(), catalog->getName());
			opened_table = true;
		});
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
		QVERIFY(opened_table);
		QVERIFY(catalog->getDiagramLayout().catalog_folded);
	}

	const auto folded_translation = [&]() {
		return click_control(owner_view, [&](const QPointF &point) {
			const auto hit = owner_view->catalogControlAt(point);
			return hit.catalog == dictionary_view && hit.translation;
		});
	};
	QVERIFY(!dictionary_view->isVisible());
	QVERIFY(choose_translations(folded_translation, {"name"}, {"description"}));
	QVERIFY(!Mdm::languageExtensionOf(dictionary)->getColumn("name"));
	QVERIFY(Mdm::languageExtensionOf(dictionary)->getColumn("description"));

	QVERIFY(choose_translations(click_translation, {}, {"title"}));
	auto *extension = Mdm::languageExtensionOf(owner);
	QVERIFY(extension && extension->getColumn("title") && !extension->getColumn("title")->isNotNull());
	QCOMPARE(extension->getDiagramDescription(), QStringLiteral("Translated fields"));
	const auto footer_translation = find_control(owner_view, [&](const QPointF &point) {
		return owner_view->translationControlAt(point);
	});
	QVERIFY(footer_translation);
	QVERIFY(viewport->mapToScene(*footer_translation).y() > owner_view->sceneBoundingRect().center().y());
	auto *extension_view = static_cast<TableView *>(extension->getOverlyingObject());
	QVERIFY(!extension_view->isVisible());
	for(auto *relationship : scene->getRelationshipViews())
		if(relationship->getUnderlyingObject()->getTable(BaseRelationship::SrcTable) == extension)
			QVERIFY(!relationship->isVisible());
	operations->undoOperation();
	QVERIFY(!Mdm::languageExtensionOf(owner));
	operations->redoOperation();
	QVERIFY(Mdm::languageExtensionOf(owner));
	extension->getColumn("title")->setNotNull(true);
	QVERIFY(choose_translations(click_translation, {"title"}, {"title"}));
	QVERIFY(!extension->getColumn("title")->isNotNull());
	operations->undoOperation();
	QVERIFY(extension->getColumn("title")->isNotNull());
	operations->redoOperation();
	QVERIFY(!extension->getColumn("title")->isNotNull());
	QVERIFY(choose_translations(click_translation, {"title"}, {"summary"}));
	QCOMPARE(Mdm::languageExtensionOf(owner), extension);
	QVERIFY(!extension->getColumn("title"));
	QVERIFY(extension->getColumn("summary") && !extension->getColumn("summary")->isNotNull());
	QCOMPARE(extension->getDiagramDescription(), QStringLiteral("Translated summary"));
	operations->undoOperation();
	QVERIFY(extension->getColumn("title") && !extension->getColumn("summary"));
	QCOMPARE(extension->getDiagramDescription(), QStringLiteral("Translated fields"));
	operations->redoOperation();
	QVERIFY(extension->getColumn("summary") && !extension->getColumn("title"));
	QCOMPARE(extension->getDiagramDescription(), QStringLiteral("Translated summary"));

	auto *catalog_extension = Mdm::languageExtensionOf(dictionary);
	QVERIFY(catalog_extension);
	const auto add_owned_sequence = [&](Table *table, std::unique_ptr<Sequence> sequence) {
		auto *key = table->getPrimaryKey()->getColumn(0, Constraint::SourceCols);
		sequence->setName(key->getName() + "s");
		sequence->setSchema(schema);
		auto *object = sequence.get();
		model->addSequence(object);
		sequence.release();
		key->setSequence(object);
		key->updateDependencies();
		return object;
	};
	auto *owner_sequence = add_owned_sequence(extension, std::move(owner_sequence_template));
	auto *catalog_sequence = add_owned_sequence(dictionary, std::move(catalog_sequence_template));
	auto *catalog_extension_sequence = add_owned_sequence(catalog_extension, std::move(catalog_extension_sequence_template));
	auto *audit_trigger = new Trigger;
	audit_trigger->setName("prjdocsts_l_audit_t");
	audit_trigger->setFunction(audit_function);
	audit_trigger->setEvent(EventType::OnInsert, true);
	audit_trigger->setExecutePerRow(true);
	catalog_extension->addTrigger(audit_trigger);
	QVERIFY(QMetaObject::invokeMethod(&widget, "configurePopupMenu", Qt::DirectConnection, Q_ARG(BaseObject *, ownership)));
	const auto unlink_dialogs = delete_selection();
	QVERIFY2(unlink_dialogs == 1, qPrintable(deletion_error));
	scene->refreshModuleMemberships();
	QCOMPARE(model->getTable("public.document"), owner);
	QCOMPARE(model->getTable("public.doc_status_d"), dictionary);
	QCOMPARE(model->getTable("public.doc_status_l"), catalog_extension);
	QCOMPARE(model->getTable("public.document_l"), extension);
	QVERIFY(!dictionary_view->isVisible());
	QCOMPARE(dictionary->getPrimaryKey()->getName(), QStringLiteral("docsts_"));
	QVERIFY(dictionary->getIndex(Mdm::foreignKeyIndexName(audit->getReferenceForeignKey()->getName())));
	QCOMPARE(catalog_sequence->getName(), QStringLiteral("docsts_s"));
	QCOMPARE(owner_sequence->getName(), QStringLiteral("doc_l_s"));
	QCOMPARE(catalog_extension_sequence->getName(), QStringLiteral("docsts_l_s"));
	QCOMPARE(audit_trigger->getName(), QStringLiteral("docsts_l_audit_t"));
	const auto check_extension_keys = [&](Table *table, const QString &mnemonic) {
		const auto primary = mnemonic + "_l_";
		QCOMPARE(table->getColumn(0)->getName(), primary);
		QCOMPARE(table->getPrimaryKey()->getName(), primary);
		QVERIFY(table->getConstraint(mnemonic + "_l_language_au"));
		auto *owner_fk = table->getConstraint(Mdm::translationForeignKeyName(mnemonic, mnemonic + "__"));
		QVERIFY(owner_fk && Mdm::foreignKeyIndex(table, owner_fk));
		QVERIFY(model->getRelationship(table, owner_fk->getReferencedTable(), owner_fk));
		for(const auto &column : {QStringLiteral("stdusr_created"), QStringLiteral("stdusr_changed")})
		{
			QVERIFY(table->getColumn(column));
			QVERIFY(!table->getConstraint(Mdm::translationForeignKeyName(mnemonic, column)));
		}
		QCOMPARE(table->getObjectList(ObjectType::Index)->size(), size_t(1));
	};
	check_extension_keys(extension, "doc");
	check_extension_keys(catalog_extension, "docsts");
	operations->undoOperation();
	QCOMPARE(model->getTable("public.prjdoc_status_l"), catalog_extension);
	QCOMPARE(audit_trigger->getName(), QStringLiteral("prjdocsts_l_audit_t"));
	check_extension_keys(catalog_extension, "prjdocsts");
	operations->redoOperation();
	QCOMPARE(model->getTable("public.doc_status_l"), catalog_extension);
	check_extension_keys(catalog_extension, "docsts");

	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto file = directory.filePath("catalogs.dbm");
	widget.saveModel(file);
	verifyUpstreamMdmExport(file, true);
	ModelWidget reopened;
	reopened.getDatabaseModel()->createSystemObjects(false);
	reopened.loadModel(file);
	reopened.getScene()->refreshModuleMemberships();
	auto *saved_catalog = reopened.getDatabaseModel()->getTable("public.doc_status_d");
	auto *saved_extension = reopened.getDatabaseModel()->getTable("public.document_l");
	QVERIFY(saved_catalog && saved_extension);
	QVERIFY(!static_cast<TableView *>(saved_catalog->getOverlyingObject())->isVisible());
	QVERIFY(!static_cast<TableView *>(saved_extension->getOverlyingObject())->isVisible());
	QVERIFY(saved_catalog->getDiagramLayout().catalog_folded);
	QVERIFY(saved_catalog->getDiagramLayout().catalog_offset.has_value());
	QCOMPARE(*saved_catalog->getDiagramLayout().catalog_offset, original_dictionary_offset);
	owner_sequence->setOwnerColumn(extension->getPrimaryKey()->getColumn(0, Constraint::SourceCols));
	auto *permission = new Permission(extension->getColumn("summary"));
	permission->setPrivilege(Permission::PrivSelect, true, false);
	model->addPermission(permission);
	auto *catalog_permission = new Permission(dictionary);
	catalog_permission->setPrivilege(Permission::PrivSelect, true, false);
	model->addPermission(catalog_permission);

	const auto check_detached = [&](Table *table) {
		QVERIFY(!table->getDatabase());
		for(auto *object : *model->getObjectList(ObjectType::BaseRelationship))
		{
			auto *link = static_cast<BaseRelationship *>(object);
			QVERIFY(link->getTable(BaseRelationship::SrcTable) != table);
			QVERIFY(link->getTable(BaseRelationship::DstTable) != table);
		}
		for(auto *child : table->getObjects())
			QVERIFY(child->getDependencies().empty());
		const auto sql = model->getSourceCode(SchemaParser::SqlCode);
		QVERIFY(!sql.contains(table->getName()));
	};
	const auto remove_translation = [&](const auto &click) {
		bool removed = false;
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form)
				return;
			const auto close_on_failure = qScopeGuard([&]() { if(!removed) form->reject(); });
			auto *button = form->findChild<QPushButton *>("mdm_remove_language_extension");
			if(button)
				button->click();
			removed = form->result() == QDialog::Accepted;
		});
		return click() && removed;
	};
	const auto before_removal = operations->getCurrentIndex();
	QVERIFY(remove_translation(click_translation));
	QCOMPARE(model->getTable("public.document"), owner);
	QVERIFY(owner->getColumn("summary"));
	QVERIFY(!Mdm::languageExtensionOf(owner));
	check_detached(extension);
	QVERIFY(model->getObjectIndex(owner_sequence) < 0);
	QVERIFY(model->getObjectIndex(permission) < 0);
	QCOMPARE(Mdm::languageExtensionOf(dictionary), catalog_extension);
	operations->undoOperation();
	QCOMPARE(operations->getCurrentIndex(), before_removal);
	QCOMPARE(Mdm::languageExtensionOf(owner), extension);
	QVERIFY(extension->getColumn("summary"));
	QVERIFY(model->getObjectIndex(owner_sequence) >= 0);
	QVERIFY(model->getObjectIndex(permission) >= 0);
	operations->redoOperation();
	QVERIFY(!Mdm::languageExtensionOf(owner));
	QCOMPARE(model->getTable("public.document"), owner);
	operations->undoOperation();

	QVERIFY(remove_translation(folded_translation));
	QCOMPARE(model->getTable("public.doc_status_d"), dictionary);
	QVERIFY(!Mdm::languageExtensionOf(dictionary));
	QCOMPARE(Mdm::languageExtensionOf(owner), extension);
	operations->undoOperation();
	QCOMPARE(Mdm::languageExtensionOf(dictionary), catalog_extension);

	QCOMPARE(enum_view->catalogParent(), owner_view);
	QVERIFY(!enum_view->isVisible());
	const auto enum_translation = [&]() {
		return click_control(owner_view, [&](const QPointF &point) {
			const auto hit = owner_view->catalogControlAt(point);
			return hit.catalog == enum_view && hit.translation;
		});
	};
	QVERIFY(choose_translations(enum_translation, {}, {"label"}));
	auto *enum_extension = Mdm::languageExtensionOf(enumeration);
	QVERIFY(enum_extension && enum_extension->getColumn("label"));
	QVERIFY(QMetaObject::invokeMethod(&widget, "configurePopupMenu", Qt::DirectConnection, Q_ARG(BaseObject *, owner)));
	const auto delete_module_dialogs = delete_selection();
	QVERIFY2(delete_module_dialogs == 1, qPrintable(deletion_error));
	for(auto *deleted : {owner, dictionary, enumeration, extension, catalog_extension, enum_extension})
		check_detached(deleted);
	QVERIFY(!consumer->getConstraint("rep_docsts_external") && !consumer->getColumn("docsts_external"));
	operations->undoOperation();
	scene->refreshModuleMemberships();
	QCOMPARE(model->getTable("public.document"), owner);
	QCOMPARE(model->getTable("public.doc_status_d"), dictionary);
	QCOMPARE(model->getTable("public.doc_format_e"), enumeration);
	QCOMPARE(Mdm::languageExtensionOf(dictionary), catalog_extension);
	QCOMPARE(Mdm::languageExtensionOf(enumeration), enum_extension);
	QVERIFY(enum_extension->getColumn("label"));
	QCOMPARE(Mdm::languageExtensionOf(owner), extension);
	QVERIFY(model->getRelationship(consumer, dictionary, reference->getReferenceForeignKey()));
	owner_view = dynamic_cast<TableView *>(owner->getOverlyingObject());
	dictionary_view = dynamic_cast<TableView *>(dictionary->getOverlyingObject());
	enum_view = dynamic_cast<TableView *>(enumeration->getOverlyingObject());
	descriptive_view = dynamic_cast<RelationshipView *>(descriptive->getOverlyingObject());
	QVERIFY(owner_view && dictionary_view && enum_view && descriptive_view);
	QCOMPARE(dictionary_view->catalogParent(), owner_view);
	QCOMPARE(enum_view->catalogParent(), owner_view);
	QVERIFY(!dictionary_view->isVisible() && !enum_view->isVisible());
	check_extension_keys(extension, "doc");
	QVERIFY(model->getObjectIndex(owner_sequence) >= 0);
	QVERIFY(model->getObjectIndex(permission) >= 0);
	const auto deletion_start = operations->getCurrentIndex();
	DiagramLayout manual_route;
	manual_route.anchors = {DiagramAnchor{DiagramSide::Top, 0.3}, DiagramAnchor{DiagramSide::Bottom, 0.6}};
	descriptive->setDiagramLayout(manual_route);
	const auto grid_alignment = ObjectsScene::isAlignObjectsToGrid();
	owner_view->moveBy(11, 17);
	const auto expected_position = ObjectsScene::alignPointToGrid(owner_view->scenePos() + original_dictionary_offset);
	ObjectsScene::setAlignObjectsToGrid(true);
	const auto restore_grid = qScopeGuard([&]() { ObjectsScene::setAlignObjectsToGrid(grid_alignment); });
	QVERIFY(click_control(owner_view, [=](const QPointF &point) {
		const auto hit = owner_view->catalogControlAt(point);
		return hit.catalog == dictionary_view && !hit.translation;
	}));
	QVERIFY(dictionary_view->isVisible());
	QVERIFY(descriptive_view->isVisible());
	QCOMPARE(dictionary_view->scenePos(), expected_position);
	QVERIFY(dictionary_view->sceneBoundingRect().left() > owner_view->sceneBoundingRect().right());
	QVERIFY(descriptive->getDiagramLayout().isEmpty());
	const auto route = descriptive_view->getDiagramRoute();
	QVERIFY(route.size() >= 2);
	QCOMPARE(route.front().x(), owner_view->sceneBoundingRect().right());
	QCOMPARE(route.back().x(), dictionary_view->sceneBoundingRect().left());
	operations->undoOperation();
	QTRY_VERIFY(!dictionary_view->isVisible());
	QVERIFY(dictionary->getDiagramLayout().catalog_folded);
	QVERIFY(descriptive->getDiagramLayout().anchors == manual_route.anchors);
	QCOMPARE(operations->getCurrentIndex(), deletion_start);

	QVERIFY(click_control(owner_view, [=](const QPointF &point) {
		const auto hit = owner_view->catalogControlAt(point);
		return hit.catalog == dictionary_view && !hit.translation;
	}));
	auto *descriptive_action = widget.findChild<QAction *>("mdm_descriptive");
	QVERIFY(descriptive_action && dictionary_view->isVisible());
	descriptive_action->trigger();
	auto *consumer_view = static_cast<TableView *>(consumer->getOverlyingObject());
	const auto from = viewport->mapFromScene(consumer_view->sceneBoundingRect().center());
	const auto to = viewport->mapFromScene(dictionary_view->sceneBoundingRect().center());
	QString conflict;
	QTimer connect_dialog;
	connect_dialog.setSingleShot(true);
	QObject::connect(&connect_dialog, &QTimer::timeout, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form)
			return;
		if(auto *buttons = form->findChild<QDialogButtonBox *>())
			buttons->button(QDialogButtonBox::Ok)->click();
		if(form->result() != QDialog::Accepted)
		{
			for(auto *label : form->findChildren<QLabel *>())
				if(label->text().contains("Remove that relationship manually"))
					conflict = label->text();
			form->reject();
		}
	});
	QTest::mousePress(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, from);
	QTest::mouseMove(viewport->viewport(), to);
	connect_dialog.start(0);
	QTest::mouseRelease(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, to);
	QVERIFY(!conflict.isEmpty());
	QVERIFY(Mdm::describeLink(descriptive));
	QCOMPARE(Mdm::describeLink(descriptive)->kind, Mdm::Kind::Descriptive);
	QCOMPARE(Mdm::describeLink(reference)->kind, Mdm::Kind::Reference);
	QCOMPARE(model->getTable("public.doc_status_l"), catalog_extension);
	operations->undoOperation();
	scene->refreshModuleMemberships();
	QVERIFY(!dictionary_view->isVisible());

	const auto select_row = [&](const QString &name) {
		auto *row = find_row(owner_view, name);
		if(!row)
			return false;
		auto *label = row->getChildObject(TableObjectView::NameLabel);
		const auto position = viewport->mapFromScene(row->mapToScene(label->boundingRect().translated(label->pos()).center()));
		QTest::mouseMove(viewport->viewport(), position);
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, position);
		return scene->selectedItems().contains(row);
	};
	QVERIFY(add_link(owner, dictionary, "backup", false));
	const auto current_fk_name = descriptive->getReferenceForeignKey()->getName();
	auto *current_unique = new Constraint;
	current_unique->setName("doc_current_u");
	current_unique->setConstraintType(ConstraintType::Unique);
	current_unique->addColumn(owner->getColumn("docsts_current"), Constraint::SourceCols);
	owner->addConstraint(current_unique);
	scene->refreshModuleMemberships();
	scene->clearSelection();
	QVERIFY(select_row("status.current"));
	QCOMPARE(delete_selection(), 1);
	QVERIFY(!owner->getColumn("docsts_current"));
	QVERIFY(!owner->getConstraint(current_fk_name) && !owner->getIndex(Mdm::foreignKeyIndexName(current_fk_name)));
	QVERIFY(!owner->getConstraint("doc_current_u"));
	QVERIFY(owner->getColumn("docsts_backup"));
	QCOMPARE(model->getTable("public.doc_status_d"), dictionary);
	QVERIFY(!dictionary_view->isVisible());

	QVERIFY(select_row("status.backup"));
	QCOMPARE(delete_selection(), 2);
	QVERIFY(deletion_error.contains("dependency"));
	QVERIFY(owner->getColumn("docsts_backup"));
	QCOMPARE(model->getTable("public.doc_status_d"), dictionary);
	scene->clearSelection();
	QVERIFY(QMetaObject::invokeMethod(&widget, "configurePopupMenu", Qt::DirectConnection, Q_ARG(BaseObject *, reference)));
	QCOMPARE(delete_selection(), 1);
	scene->clearSelection();
	QVERIFY(select_row("status.backup"));
	QVERIFY(select_row("title"));
	const auto delete_dialogs = delete_selection();
	QVERIFY2(delete_dialogs == 1, qPrintable(deletion_error));
	QVERIFY(!owner->getColumn("docsts_backup") && !owner->getColumn("title"));
	QVERIFY(!model->getTable("public.doc_status_d") && !model->getTable("public.doc_status_l"));
	check_detached(dictionary);
	check_detached(catalog_extension);
	QVERIFY(model->getObjectIndex(catalog_sequence) < 0 && model->getObjectIndex(catalog_extension_sequence) < 0);
	QVERIFY(model->getObjectIndex(catalog_permission) < 0);

	operations->undoOperation();
	scene->refreshModuleMemberships();
	QVERIFY(owner->getColumn("docsts_backup") && owner->getColumn("title"));
	QCOMPARE(model->getTable("public.doc_status_d"), dictionary);
	QVERIFY(Mdm::languageExtensionOf(dictionary)->getColumn("description"));
	check_extension_keys(catalog_extension, "docsts");
	QVERIFY(model->getObjectIndex(catalog_sequence) >= 0 && model->getObjectIndex(catalog_extension_sequence) >= 0);
	QVERIFY(model->getObjectIndex(catalog_permission) >= 0);
	QVERIFY(find_row(owner_view, "status.backup"));
	operations->redoOperation();
	QVERIFY(!model->getTable("public.doc_status_d") && !model->getTable("public.doc_status_l"));

	QVERIFY(click_control(owner_view, [=](const QPointF &point) {
		const auto hit = owner_view->catalogControlAt(point);
		return hit.catalog == enum_view && !hit.translation;
	}));
	QVERIFY(enum_view->isVisible());
	QVERIFY(QMetaObject::invokeMethod(&widget, "configurePopupMenu", Qt::DirectConnection, Q_ARG(BaseObject *, enum_link)));
	QCOMPARE(delete_selection(), 1);
	QVERIFY(enumeration->getDatabase() == model);
}
catch(Exception &error)
{
	QFAIL(qPrintable(error.getExceptionsText()));
}

void ModelWidgetTest::creatingModuleByDraggingMdmRelationship_data()
{
	QTest::addColumn<QString>("action_name");
	QTest::addColumn<QString>("start_name");
	QTest::addColumn<QString>("purpose");
	QTest::addColumn<QString>("path");
	QTest::addColumn<bool>("outside_path");
	QTest::addColumn<bool>("mandatory");
	QTest::addColumn<bool>("cancel");
	QTest::addColumn<QString>("constraint_name");

	for(const auto &suffix : {QString(), QStringLiteral("_d"), QStringLiteral("_e"), QStringLiteral("_r"), QStringLiteral("_m")})
		QTest::newRow(qPrintable("membership " + (suffix.isEmpty() ? QStringLiteral("business") : suffix)))
			<< QStringLiteral("mdm_membership") << QStringLiteral("customer")
			<< suffix << QStringLiteral("cus") << false << false << false << QString();
	QTest::newRow("ownership with namespace endpoint") << QStringLiteral("mdm_ownership") << QStringLiteral("cus_attribute_m")
		<< QStringLiteral("_r") << QStringLiteral("cusatr") << false << true << false << QStringLiteral("cusatrval2__relatedItem");
	QTest::newRow("ownership with standard effectivity") << QStringLiteral("mdm_ownership") << QStringLiteral("cus_attribute_m")
		<< QStringLiteral("_d") << QStringLiteral("cusatr") << false << true << false << QStringLiteral("cusatrval2__relatedItem");
	QTest::newRow("ownership outside path") << QStringLiteral("mdm_ownership_outside_path") << QStringLiteral("cus_attribute_m")
		<< QStringLiteral("_r") << QString() << true << false << false << QStringLiteral("val_cus__relatedItem");
	QTest::newRow("descriptive") << QStringLiteral("mdm_descriptive") << QStringLiteral("customer")
		<< QStringLiteral("_d") << QStringLiteral("cus") << false << true << false << QStringLiteral("cus0val_relatedItem");
	QTest::newRow("descriptive nullable") << QStringLiteral("mdm_descriptive") << QStringLiteral("customer")
		<< QStringLiteral("_e") << QStringLiteral("cus") << false << false << false << QStringLiteral("cus0val_relatedItem");
	QTest::newRow("reference") << QStringLiteral("mdm_reference") << QStringLiteral("customer")
		<< QStringLiteral("_r") << QString() << false << false << false << QStringLiteral("cus_val_relatedItem");
	QTest::newRow("reference to external dictionary") << QStringLiteral("mdm_reference") << QStringLiteral("customer")
		<< QStringLiteral("_d") << QString() << false << true << false << QStringLiteral("cus_val_relatedItem");
	QTest::newRow("reference to namespace without physical FK to it") << QStringLiteral("mdm_reference") << QStringLiteral("customer")
		<< QStringLiteral("_m") << QStringLiteral("cusatr") << false << false << false << QStringLiteral("cus0_relatedItem");
	QTest::newRow("invalid and canceled") << QStringLiteral("mdm_descriptive") << QStringLiteral("customer")
		<< QStringLiteral("_d") << QStringLiteral("cus") << false << true << true << QString();
}

void ModelWidgetTest::creatingModuleByDraggingMdmRelationship()
{
	QFETCH(QString, action_name);
	QFETCH(QString, start_name);
	QFETCH(QString, purpose);
	QFETCH(QString, path);
	QFETCH(bool, outside_path);
	QFETCH(bool, mandatory);
	QFETCH(bool, cancel);
	QFETCH(QString, constraint_name);
	const bool membership = action_name == "mdm_membership";
	const bool ownership = action_name == "mdm_ownership" || action_name == "mdm_ownership_outside_path";
	const bool descriptive = action_name == "mdm_descriptive";
	const bool effectivity = ownership && purpose == "_d";

	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	auto *operations = widget.getOperationList();
	model->createSystemObjects(true);
	auto make_table = [&](const QString &name, const QString &key_name, const QPointF &pos) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model->getObject("public", ObjectType::Schema));
		table->setPosition(pos);
		auto *column = new Column;
		column->setName(key_name);
		column->setType(PgSqlType("integer"));
		table->addColumn(column);
		auto *primary = new Constraint;
		primary->setName("pk_" + key_name);
		primary->setConstraintType(ConstraintType::PrimaryKey);
		primary->addColumn(column, Constraint::SourceCols);
		table->addConstraint(primary);
		model->addTable(table);
		return table;
	};
	auto *customer = make_table("customer", "cus_", QPointF(0, 0));
	auto *attributes = membership ? nullptr : make_table("cus_attribute_m", "cusatr_", QPointF(0, 180));
	auto *source = start_name == "customer" ? customer : attributes;
	widget.resize(1040, 740);
	widget.show();
	QTest::qWait(50);
	auto *view = widget.getViewport();
	widget.getScene()->setSceneRect(QRectF(-200, -200, 1000, 800));
	view->centerOn(300, 180);
	auto *source_view = dynamic_cast<TableView *>(source->getOverlyingObject());
	QVERIFY(source_view);
	const auto from = view->mapFromScene(source_view->sceneBoundingRect().center());
	const auto to = view->mapFromScene(QPointF(480, 300));
	QVERIFY(view->viewport()->rect().contains(from));
	QVERIFY(view->viewport()->rect().contains(to));
	auto *action = widget.findChild<QAction *>(action_name);
	QVERIFY(action);
	const auto previous_count = operations->getCurrentSize();
	widget.setModified(false);
	action->trigger();
	QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, from);
	QTest::mouseMove(view->viewport(), to);

	bool found_form = false, has_outside_path = false, shown_outside_path = false, shown_mandatory = false;
	bool membership_choices = false;
	QString shown_path, validation_error;
	QTimer::singleShot(0, &widget, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form || form->objectName() != "mdm_module_form")
			return;
		found_form = true;
		if(auto *outside = form->findChild<QCheckBox *>("mdm_outside_path"))
		{
			has_outside_path = true;
			shown_outside_path = outside->isChecked();
		}
		if(action_name == "mdm_reference")
		{
			auto *path_box = form->findChild<QComboBox *>("mdm_module_parent");
			path_box->setCurrentIndex(path.isEmpty() ? 0 : path_box->findData(path));
		}
		shown_path = form->findChild<QLabel *>("mdm_path")->text();
		form->findChild<QLineEdit *>("mdm_module_name")->setText("value");
		form->findChild<QLineEdit *>("mdm_module_mnemonic")->setText(cancel ? "12" : "val");
		const QStringList suffixes {"", "_d", "_e", "_r", "_l", "_m"};
		auto *purpose_box = form->findChild<QButtonGroup *>("mdm_module_purpose");
		if(membership)
		{
			const auto buttons = purpose_box->buttons();
			membership_choices = buttons.size() == 5 && purpose_box->checkedId() == 0 && !purpose_box->button(4) &&
					std::all_of(buttons.begin(), buttons.end(), [](const auto *button) { return button->isEnabled(); });
		}
		purpose_box->button(suffixes.indexOf(purpose))->setChecked(true);
		if(effectivity)
		{
			form->findChild<QCheckBox *>("mdm_optional_effectiveDati")->setChecked(true);
			form->findChild<QCheckBox *>("mdm_optional_expiryDati")->setChecked(true);
		}
		if(!membership)
		{
			auto *mandatory_checkbox = form->findChild<QCheckBox *>("mdm_mandatory");
			shown_mandatory = mandatory_checkbox->isChecked();
			mandatory_checkbox->setChecked(mandatory);
			form->findChild<QLineEdit *>("mdm_relationship_role")->setText("relatedItem");
		}
		form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
		if(form->result() != QDialog::Accepted)
		{
			validation_error = form->findChild<QLabel *>("mdm_form_error")->text();
			form->reject();
		}
	});
	QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, to);
	QVERIFY(found_form);
	QVERIFY(!membership || membership_choices);
	QCOMPARE(shown_path, path.isEmpty() ? QStringLiteral("Root") : path);
	QCOMPARE(has_outside_path, ownership);
	QCOMPARE(shown_outside_path, outside_path);
	QCOMPARE(shown_mandatory, ownership || descriptive);
	if(cancel)
	{
		QVERIFY(!validation_error.isEmpty());
		QCOMPARE(model->getObjectCount(ObjectType::Table), 2u);
		QCOMPARE(operations->getCurrentSize(), previous_count);
		QVERIFY(!widget.isModified());
		return;
	}
	QVERIFY2(validation_error.isEmpty(), qPrintable(validation_error));

	const auto signature = "public." + (path.isEmpty() ? QString() : path + '_') + "value" + purpose;
	auto *created = model->getTable(signature);
	QVERIFY(created);
	QCOMPARE(created->getPrimaryKey()->getColumn(0, Constraint::SourceCols)->getName(), path + "val_");
	QCOMPARE(created->getPrimaryKey()->getName(), path + "val_");
	QVERIFY(QLineF(created->getPosition(), QPointF(480, 300)).length() < 3.0);
	const bool namespace_reference = action_name == "mdm_reference" && purpose == "_m";
	const auto fk_name = (ownership ? QStringLiteral("cus__") : namespace_reference ? QStringLiteral("cus_") : path + "val_") + "relatedItem";
	if(membership)
	{
		if(purpose == "_m")
			QCOMPARE(created->getColumnCount(), 1u);
		QCOMPARE(model->getObjectCount(ObjectType::BaseRelationship), 0u);
		widget.getScene()->refreshModuleMemberships();
		const auto edges = widget.getScene()->moduleMemberships();
		QCOMPARE(edges.size(), 1);
		QCOMPARE(edges.front().first->getUnderlyingObject(), source);
		QCOMPARE(edges.front().second->getUnderlyingObject(), created);
	}
	else
	{
		auto *owner = ownership ? created : customer;
		auto *target = (ownership || namespace_reference) ? customer : created;
		auto *fk = dynamic_cast<Constraint *>(owner->getObject(constraint_name, ObjectType::Constraint));
		QVERIFY(fk);
		auto *index = Mdm::foreignKeyIndex(owner, fk);
		QVERIFY(index);
		QCOMPARE(index->getName(), Mdm::foreignKeyIndexName(constraint_name));
		QCOMPARE(fk->getReferencedTable(), target);
		QCOMPARE(owner->getColumn(fk_name)->isNotNull(), mandatory);
		if(effectivity)
		{
			auto *exclude = Mdm::standardEffectivityConstraint(created);
			QVERIFY(exclude && model->getExtension("btree_gist"));
			QCOMPARE(exclude->getExcludeElements().size(), size_t(2));
			QCOMPARE(exclude->getExcludeElement(0).getColumn(), owner->getColumn(fk_name));
		}
		if(ownership)
			QCOMPARE(fk->getActionType(Constraint::DeleteAction).getTypeId(), ActionType::Cascade);
		auto *relationship = model->getRelationship(owner, target, fk);
		QVERIFY(relationship);
		const auto link = Mdm::describeLink(relationship);
		QVERIFY(link);
		QCOMPARE(link->kind, ownership ? Mdm::Kind::Ownership : descriptive ? Mdm::Kind::Descriptive : Mdm::Kind::Reference);
		QCOMPARE(link->in_path, (ownership || descriptive) && !outside_path);
		QCOMPARE(link->graphical_target, ownership ? attributes : created);
		QCOMPARE(link->role, QStringLiteral("relatedItem"));
		if(descriptive)
		{
			auto *relationship_view = dynamic_cast<RelationshipView *>(relationship->getOverlyingObject());
			QVERIFY(relationship_view);
			const auto items = relationship_view->childItems();
			const auto marker = std::find_if(items.begin(), items.end(), [](const QGraphicsItem *item) {
				return item->isVisible() && item->zValue() == 3 && dynamic_cast<const QGraphicsPathItem *>(item);
			});
			QVERIFY(marker != items.end());
			const auto glyph = static_cast<QGraphicsPathItem *>(*marker)->path();
			QCOMPARE(glyph.toSubpathPolygons().size(), mandatory ? 1 : 2);

			if(mandatory)
			{
				const auto label_item = std::find_if(items.begin(), items.end(), [](QGraphicsItem *item) {
					auto *text = dynamic_cast<QGraphicsSimpleTextItem *>(item);
					return text && text->text() == "relatedItem";
				});
				QVERIFY(label_item != items.end());
				auto *label = static_cast<QGraphicsSimpleTextItem *>(*label_item);
				QCOMPARE(label->brush().color(), QColor(Qt::white));
				QVERIFY(!label->font().italic());
				QCOMPARE(label->font().weight(), QFont::Normal);
				QCOMPARE(label->acceptedMouseButtons(), Qt::MouseButtons(Qt::NoButton));

				const bool grid_alignment = ObjectsScene::isAlignObjectsToGrid();
				const auto restore_grid = qScopeGuard([&]() { ObjectsScene::setAlignObjectsToGrid(grid_alignment); });
				ObjectsScene::setAlignObjectsToGrid(false);
				auto *target_view = relationship_view->getDiagramTable(BaseRelationship::DstTable);
				static_cast<TableView *>(attributes->getOverlyingObject())->setLayoutPosition(QPointF(690, 500));
				const auto source_box = source_view->sceneBoundingRect();
				const auto target_box = target_view->sceneBoundingRect();
				relationship->setLabelDistance(BaseRelationship::RelNameLabel, QPointF(220, 180));
				for(bool vertical : {false, true})
				{
					const auto position = vertical ?
							QPointF(source_box.center().x() - target_box.width() / 2, source_box.bottom() + 220) :
							QPointF(source_box.right() + 220, source_box.center().y() - target_box.height() / 2);
					target_view->setLayoutPosition(position);
					relationship_view->invalidateRoute();
					const auto route = relationship_view->getDiagramRoute();
					QVERIFY(route.size() >= 2);
					// The label follows the outgoing leg even when the automatic route bends.
					const QLineF first_segment(route[0], route[1]);
					QVERIFY(first_segment.length() > 0);
					const auto direction = (first_segment.p2() - first_segment.p1()) / first_segment.length();
					QCOMPARE(std::abs(label->rotation()), qFuzzyIsNull(direction.x()) ? 90.0 : 0.0);
					const auto center = label->mapToScene(label->boundingRect().center());
					const auto delta = center - relationship_view->getMdmEndpoint(BaseRelationship::SrcTable);
					const double gap = std::abs(direction.x() * delta.y() - direction.y() * delta.x()) - label->boundingRect().height() / 2;
					const double factor = std::max(0.5, BaseObjectView::getFontFactor()) * BaseObjectView::getScreenDpiFactor();
					const double leg_length = QLineF(relationship_view->getMdmEndpoint(BaseRelationship::SrcTable), first_segment.p2()).length();
					const double expected_start = std::clamp(leg_length - label->boundingRect().width() - 3 * factor,
															 0.0, 17 * factor);
					const double expected_gap = expected_start < 14 * factor ? 9 * factor : 3 * factor;
					QVERIFY(std::abs(gap - expected_gap) < 0.1);
					const double near_end = QPointF::dotProduct(delta, direction) - label->boundingRect().width() / 2;
					QVERIFY(std::abs(near_end - expected_start) < 0.1);

					const auto pos = label->pos();
					const auto hit = view->mapFromScene(center);
					QVERIFY(view->viewport()->rect().contains(hit));
					QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
					QTest::mouseMove(view->viewport(), hit + QPoint(40, 35));
					QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, hit + QPoint(40, 35));
					QCOMPARE(label->pos(), pos);
					QVERIFY(relationship->getDiagramLayout().isEmpty());
					QCOMPARE(relationship->getLabelDistance(BaseRelationship::RelNameLabel), QPointF(220, 180));
				}

				bool label_opened = false;
				QTimer::singleShot(0, &widget, [&]() {
					auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
					if(!form || form->objectName() != "mdm_relationship_label_form")
						return;
					auto *field = form->findChild<QLineEdit *>("mdm_relationship_role");
					label_opened = field && field->text() == "relatedItem";
					if(!label_opened)
					{
						form->reject();
						return;
					}
					field->setText("billingItem");
					form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
				});
				const auto label_hit = view->mapFromScene(label->mapToScene(label->boundingRect().center()));
				QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, label_hit);
				QVERIFY(label_opened);
				QCOMPARE(Mdm::describeLink(relationship)->role, QStringLiteral("billingItem"));
				const auto renamed_fk = QString(constraint_name).replace("relatedItem", "billingItem");
				QCOMPARE(fk->getName(), renamed_fk);
				QCOMPARE(index->getName(), Mdm::foreignKeyIndexName(renamed_fk));
				QVERIFY(owner->getColumn(QString(fk_name).replace("relatedItem", "billingItem"))->isNotNull());
				operations->undoOperation();
				QCOMPARE(Mdm::describeLink(relationship)->role, QStringLiteral("relatedItem"));
				QCOMPARE(fk->getName(), constraint_name);
				QCOMPARE(index->getName(), Mdm::foreignKeyIndexName(constraint_name));
			}
		}
	}

	operations->undoOperation();
	QVERIFY(!model->getTable(signature));
	if(effectivity)
		QVERIFY(!model->getExtension("btree_gist"));
	QCOMPARE(model->getObjectCount(ObjectType::BaseRelationship), 0u);
	QCOMPARE(customer->getColumnCount(), 1u);
	operations->redoOperation();
	QVERIFY(model->getTable(signature));
	QCOMPARE(model->getObjectCount(ObjectType::BaseRelationship), membership ? 0u : 1u);

	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const auto file = temporary.filePath("mdm.dbm");
	widget.saveModel(file);
	DatabaseModel loaded;
	loaded.createSystemObjects(false);
	loaded.loadModel(file);
	QVERIFY(loaded.getTable(signature));
	if(effectivity)
		QVERIFY(Mdm::standardEffectivityConstraint(loaded.getTable(signature)));
	QCOMPARE(loaded.getObjectCount(ObjectType::BaseRelationship), membership ? 0u : 1u);
	if(membership)
	{
		ModelWidget reopened;
		reopened.getDatabaseModel()->createSystemObjects(false);
		reopened.loadModel(file);
		reopened.getScene()->refreshModuleMemberships();
		const auto edges = reopened.getScene()->moduleMemberships();
		QCOMPARE(edges.size(), 1);
		QCOMPARE(edges.front().first->getUnderlyingObject()->getSignature(), source->getSignature());
		QCOMPARE(edges.front().second->getUnderlyingObject()->getSignature(), signature);
	}
	else
	{
		const auto link = Mdm::describeLink(loaded.getRelationship(0, ObjectType::BaseRelationship));
		QVERIFY(link);
		QCOMPARE(link->kind, ownership ? Mdm::Kind::Ownership : descriptive ? Mdm::Kind::Descriptive : Mdm::Kind::Reference);
		QCOMPARE(link->in_path, (ownership || descriptive) && !outside_path);
		QCOMPARE(link->graphical_target->getSignature(), ownership ? QStringLiteral("public.cus_attribute_m") : signature);
		QVERIFY(loaded.getSourceCode(SchemaParser::SqlCode).contains("FOREIGN KEY"));
	}
	verifyUpstreamMdmExport(file, !membership);
}

namespace
{
bool externalDescriptionFollowsType(QDialog *form)
{
	auto *type = form->findChild<QComboBox *>("mdm_external_type");
	auto *description = form->findChild<QPlainTextEdit *>("mdm_table_description");
	auto *fields = type ? qobject_cast<QFormLayout *>(type->parentWidget()->layout()) : nullptr;
	if(!fields || !description)
		return false;
	int type_row, description_row;
	QFormLayout::ItemRole role;
	fields->getWidgetPosition(type, &type_row, &role);
	fields->getWidgetPosition(description, &description_row, &role);
	return type_row >= 0 && description_row == type_row + 1;
}

Table *addExternalTestModule(DatabaseModel *model, const QString &name, const QString &key_name,
							 const QString &type = QStringLiteral("bigint"), const QPointF &position = {})
{
	auto *table = new Table;
	table->setName(name);
	table->setSchema(model->getSchema("public"));
	table->setPosition(position);
	auto *key = new Column;
	key->setName(key_name);
	key->setType(PgSqlType(type));
	table->addColumn(key);
	auto *primary = new Constraint;
	primary->setName(key_name);
	primary->setConstraintType(ConstraintType::PrimaryKey);
	primary->addColumn(key, Constraint::SourceCols);
	table->addConstraint(primary);
	model->addTable(table);
	return table;
}
}

void ModelWidgetTest::importsAndEditsExternalWithDependentKeys() try
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const auto source_file = temporary.filePath("owner.dbm");
	{
		DatabaseModel source;
		source.createSystemObjects(true);
		addExternalTestModule(&source, "standard_m", "std_", "integer");
		auto *user = addExternalTestModule(&source, "std_user", "stdusr_");
		auto *key = user->getColumn(0);
		key->setIdentityType(IdentityType::ByDefault);
		user->setDiagramDescription("Owner diagram\\nAccount");
		key->setDiagramDescription("Owner key");
		auto *extra = new Column;
		extra->setName("displayName");
		extra->setType(PgSqlType("text"));
		user->addColumn(extra);
		addExternalTestModule(&source, "device", "dev_");
		addExternalTestModule(&source, "std_account", "stdacc_");
		addExternalTestModule(&source, "user_l", "lan_");
		addExternalTestModule(&source, "broken", "brk_", "integer");
		source.saveModel(source_file, SchemaParser::XmlCode);
	}
	const auto source_contents = UtilsNs::loadFile(source_file);

	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	auto *operations = widget.getOperationList();
	model->createSystemObjects(true);
	auto *local = addExternalTestModule(model, "device", "dev_");
	auto *dependent = addExternalTestModule(model, "ticket", "tic_");
	auto *external_action = widget.findChild<QAction *>("mdm_new_external");
	QVERIFY(external_action);

	const auto import = [&](bool choose_user) {
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if(!form)
				return;
			const auto close = qScopeGuard([&]() { if(form->isVisible()) form->reject(); });
			QCOMPARE(form->objectName(), QStringLiteral("mdm_external_form"));
			form->findChild<QTabWidget *>()->setCurrentIndex(1);
			auto *history = form->findChild<QComboBox *>("mdm_external_source_file");
			auto *tree = form->findChild<QTreeWidget *>("mdm_external_sources");
			if(!choose_user)
				QVERIFY(history->findText(QFileInfo(source_file).canonicalFilePath()) >= 0);
			history->setEditText(source_file);
			form->findChild<QPushButton *>("mdm_external_read_source")->click();
			QCOMPARE(tree->topLevelItemCount(), 3);
			QCOMPARE(tree->topLevelItem(0)->text(0), QStringLiteral("broken [brk]"));
			QVERIFY(tree->topLevelItem(0)->text(2).contains("bigint"));
			QCOMPARE(tree->topLevelItem(1)->text(0), QStringLiteral("device [dev]"));
			QVERIFY(tree->topLevelItem(1)->text(2).startsWith("Conflict"));
			auto *root = tree->topLevelItem(2);
			QCOMPARE(root->text(0), QStringLiteral("standard_m [std]"));
			QVERIFY(!(root->flags() & Qt::ItemIsSelectable));
			QCOMPARE(root->childCount(), 2);
			QCOMPARE(root->child(0)->text(0), QStringLiteral("std_account [acc]"));
			auto *user = root->child(1);
			QCOMPARE(user->text(0), QStringLiteral("std_user [usr]"));
			if(choose_user)
			{
				QVERIFY(user->flags() & Qt::ItemIsSelectable);
				tree->setCurrentItem(user);
				form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
			}
			else
			{
				QCOMPARE(user->text(2), QStringLiteral("Imported"));
				QVERIFY(!(user->flags() & Qt::ItemIsSelectable));
			}
		});
		external_action->trigger();
	};

	// Reading and cancelling records the source before any table is imported.
	QTimer::singleShot(0, &widget, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		const auto close = qScopeGuard([&]() { if(form) form->reject(); });
		QVERIFY(form);
		form->findChild<QTabWidget *>()->setCurrentIndex(1);
		form->findChild<QComboBox *>("mdm_external_source_file")->setEditText(source_file);
		form->findChild<QPushButton *>("mdm_external_read_source")->click();
		QVERIFY(form->findChild<QTreeWidget *>()->topLevelItemCount() > 0);
	});
	external_action->trigger();
	QVERIFY(!model->getTable("public.std_user"));
	{
		QSettings settings(GlobalAttributes::getPath(GlobalAttributes::getConfigurationsPath(), "mdm-external.ini"), QSettings::IniFormat);
		QVERIFY(settings.value("mdm/external-source-history").toStringList().contains(QFileInfo(source_file).canonicalFilePath()));
	}
	import(true);
	auto *external = model->getTable("public.std_user");
	QVERIFY(Mdm::isExternal(external));
	QCOMPARE(model->getObjectCount(ObjectType::Table), 3u);
	QCOMPARE(model->getObjectCount(ObjectType::BaseRelationship), 0u);
	QCOMPARE(external->getColumnCount(), 1u);
	QVERIFY(external->getColumn(0)->isIdentity());
	QCOMPARE(external->getDiagramDescription(), QStringLiteral("Owner diagram\\nAccount"));
	QCOMPARE(external->getColumn(0)->getDiagramDescription(), QStringLiteral("Owner key"));
	QCOMPARE(UtilsNs::loadFile(source_file), source_contents);
	import(false);

	const auto connect = [&](Mdm::Kind kind, Table *start, Table *end, const QString &role, bool outside) {
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			const auto close = qScopeGuard([&]() { if(form && form->isVisible()) form->reject(); });
			QVERIFY(form && form->objectName() == "mdm_relationship_form");
			form->findChild<QLineEdit *>("mdm_relationship_role")->setText(role);
			form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
		});
		return Mdm::connectModules(&widget, model, operations, kind, start, end, nullptr, {}, outside);
	};
	QVERIFY(connect(Mdm::Kind::Reference, local, external, "reporter", false));
	QVERIFY(connect(Mdm::Kind::Ownership, external, dependent, "owner", true));
	QVERIFY(!connect(Mdm::Kind::Reference, external, local, {}, false));
	QCOMPARE(external->getColumnCount(), 1u);
	auto *reference = local->getConstraint("dev_stdusr_reporter");
	auto *ownership = dependent->getConstraint("tic_stdusr__owner");
	QVERIFY(reference && ownership && local->getIndex(Mdm::foreignKeyIndexName(reference->getName())) && dependent->getIndex(Mdm::foreignKeyIndexName(ownership->getName())));
	QCOMPARE(ownership->getActionType(Constraint::DeleteAction).getTypeId(), ActionType::Cascade);

	auto *translation = addExternalTestModule(model, "device_l", "dev_l_");
	const auto add_translation_key = [&](Table *target, const QString &name) {
		auto *target_key = target->getColumn(0);
		auto *column = new Column;
		column->setName(name);
		column->setType(target_key->getType());
		translation->addColumn(column);
		auto *fk = new Constraint;
		fk->setName(Mdm::translationForeignKeyName("dev", name));
		fk->setConstraintType(ConstraintType::ForeignKey);
		fk->setReferencedTable(target);
		fk->addColumn(column, Constraint::SourceCols);
		fk->addColumn(target_key, Constraint::ReferencedCols);
		translation->addConstraint(fk);
		auto *index = new Index;
		index->setName(Mdm::foreignKeyIndexName(fk->getName()));
		index->setIndexingType(IndexingType::Btree);
		index->addIndexElement(column, nullptr, nullptr, false, false, false);
		translation->addIndex(index);
		return fk;
	};
	add_translation_key(local, "dev__");
	auto *translation_fk = add_translation_key(external, "stdusr_created");
	model->updateTableFKRelationships(translation);
	QCOMPARE(Mdm::translationOwner(translation), local);

	const auto sql = model->getSourceCode(SchemaParser::SqlCode);
	QVERIFY(sql.contains("FOREIGN KEY") && sql.contains("dev_stdusr_reporter") && sql.contains("tic_stdusr__owner"));
	QVERIFY(sql.contains("CREATE INDEX dev_stdusr_reporter_f") && sql.contains("CREATE INDEX tic_stdusr__owner_f"));
	QVERIFY(!sql.contains("CREATE TABLE public.std_user") && !sql.contains("Owner diagram") && !sql.contains("COMMENT ON COLUMN"));
	model->setGenDisabledObjsCode(true);
	QVERIFY(!model->getSourceCode(SchemaParser::SqlCode).contains("CREATE TABLE public.std_user"));
	model->setGenDisabledObjsCode(false);

	QVERIFY(Mdm::applyExternalEdit(model, operations, external, {"std", "user", "usr"}, "New diagram", "New key").isEmpty());
	QCOMPARE(external->getDiagramLayout().external_table->source_file, QFileInfo(source_file).canonicalFilePath());
	QCOMPARE(model->getSourceCode(SchemaParser::SqlCode), sql);

	const auto local_file = temporary.filePath("local.dbm");
	external->setPosition({400, 220});
	widget.saveModel(local_file);
	QVERIFY(UtilsNs::loadFile(local_file).contains("pgmodeler-mdm-layout"));
	verifyUpstreamMdmExport(local_file, true);
	{
		MainWindow window;
		window.initMainWindow();
		window.resize(1100, 770);
		window.show();
		window.loadModel(local_file);
		auto *local_model = window.getCurrentModel();
		QVERIFY(local_model);
		auto *local_external = local_model->getDatabaseModel()->getTable("public.std_user");
		QVERIFY(local_external);
		auto *viewport = local_model->getViewport();
		auto *external_view = static_cast<TableView *>(local_external->getOverlyingObject());
		viewport->centerOn(external_view);
		QCoreApplication::processEvents();
		const auto bounds = external_view->sceneBoundingRect();
		const auto find_field = [&](auto hit) -> QPoint {
			for(int y = 1; y < bounds.height(); ++y)
				for(int x = 1; x < bounds.width(); ++x)
				{
					const auto point = viewport->mapFromScene(bounds.topLeft() + QPointF(x, y));
					if(viewport->viewport()->rect().contains(point) && (external_view->*hit)(viewport->mapToScene(point)))
						return point;
				}
			return {};
		};
		const auto header_point = find_field(&TableView::moduleNameAt);
		const auto mnemonic_point = find_field(&TableView::moduleMnemonicAt);
		QVERIFY(!header_point.isNull() && !mnemonic_point.isNull());
		const auto background = viewport->mapFromScene(bounds.center());
		QVERIFY(viewport->viewport()->rect().contains(background));
		QVERIFY(!external_view->moduleNameAt(viewport->mapToScene(background)));
		QVERIFY(!external_view->moduleMnemonicAt(viewport->mapToScene(background)));
		const auto edit_on_click = [&](const QPoint &point) {
			bool opened = false;
			QTimer poll;
			QObject::connect(&poll, &QTimer::timeout, &window, [&]() {
				auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if(!form)
					return;
				poll.stop();
				opened = form->objectName() == "mdm_external_form";
				form->reject();
			});
			poll.start(10);
			QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, point);
			QTRY_VERIFY(opened);
			QCOMPARE(window.getCurrentModel(), local_model);
		};
		edit_on_click(header_point);
		edit_on_click(mnemonic_point);
		QTest::mouseDClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, header_point);
		QTest::mouseDClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, mnemonic_point);
		QCOMPARE(window.getModelCount(), 1);
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, background);
		QTest::mouseDClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, background);
		QCOMPARE(window.getModelCount(), 2);
		auto *source = window.getCurrentModel();
		QVERIFY(source != local_model);
		auto *source_table = source->getDatabaseModel()->getTable("public.std_user");
		QVERIFY(source_table);
		QTRY_COMPARE(source->getSelectedObjects(), (std::vector<BaseObject *>{source_table}));
		QCOMPARE(local_external->getDiagramDescription(), QStringLiteral("New diagram"));
		auto *models = window.findChild<ModelNavigationWidget *>();
		QVERIFY(models);
		static_cast<TableView *>(source_table->getOverlyingObject())->setSelected(false);
		models->setCurrentIndex(0);
		QCOMPARE(window.getCurrentModel(), local_model);
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, background);
		QTest::mouseDClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, background);
		QCOMPARE(window.getCurrentModel(), source);
		QCOMPARE(window.getModelCount(), 2);
		QTRY_COMPARE(source->getSelectedObjects(), (std::vector<BaseObject *>{source_table}));

		const auto configure_external = [&]() {
			return QMetaObject::invokeMethod(local_model, "configurePopupMenu", Qt::DirectConnection, Q_ARG(BaseObject *, local_external));
		};
		models->setCurrentIndex(0);
		QVERIFY(configure_external());
		auto *open = local_model->findChild<QAction *>("mdm_open_external_source");
		QVERIFY(open);
		open->trigger();
		QCOMPARE(window.getCurrentModel(), source);
		QCOMPARE(window.getModelCount(), 2);

		const auto edit_source = [&](const auto &edit) {
			models->setCurrentIndex(0);
			QVERIFY(configure_external());
			bool handled = false;
			QTimer::singleShot(0, local_model, [&]() {
				auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				const auto close = qScopeGuard([&]() { if(form && form->isVisible()) form->reject(); });
				QVERIFY(form && externalDescriptionFollowsType(form));
				auto *field = form->findChild<QLineEdit *>("mdm_external_link_file");
				QVERIFY(field);
				handled = true;
				edit(form, field);
			});
			QVERIFY(QMetaObject::invokeMethod(local_model, "editObject", Qt::DirectConnection));
			QVERIFY(handled);
		};
		edit_source([](QDialog *form, QLineEdit *field) {
			QCOMPARE(field->text(), QStringLiteral("owner.dbm"));
			auto *open_link = form->findChild<QPushButton *>("mdm_external_open_link");
			QVERIFY(open_link && open_link->isEnabled());
			open_link->click();
		});
		QCOMPARE(window.getCurrentModel(), source);

		const auto saved_path = QFileInfo(source_file).canonicalFilePath();
		const auto source_link = [&]() { return local_external->getDiagramLayout().external_table->source_file; };
		edit_source([](QDialog *form, QLineEdit *field) { field->clear(); form->reject(); });
		QCOMPARE(source_link(), saved_path);
		const auto save_source_path = [&](const QString &path) {
			edit_source([&](QDialog *form, QLineEdit *field) {
				field->setText(path);
				form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
			});
		};
		const auto original_definition = local_model->getDatabaseModel()->getSourceCode(SchemaParser::SqlCode);
		save_source_path({});
		QVERIFY(source_link().isEmpty());
		QVERIFY(Mdm::isExternal(local_external) && local_external->isSQLDisabled());
		edit_on_click(mnemonic_point);
		QCOMPARE(local_model->getDatabaseModel()->getSourceCode(SchemaParser::SqlCode), original_definition);
		auto *local_operations = local_model->getOperationList();
		local_operations->undoOperation();
		QCOMPARE(source_link(), saved_path);
		local_operations->redoOperation();
		QVERIFY(source_link().isEmpty());
		QVERIFY(QDir(temporary.path()).mkpath("relinked"));
		const auto relinked = temporary.filePath("relinked/owner.dbm");
		QVERIFY(QFile::copy(source_file, relinked));
		save_source_path(QDir::toNativeSeparators("relinked/owner.dbm"));
		QCOMPARE(source_link(), QFileInfo(relinked).canonicalFilePath());
		QVERIFY(QDir(temporary.path()).mkpath("local"));
		const auto relinked_local = temporary.filePath("local/local-relinked.dbm");
		local_model->saveModel(relinked_local);
		const QRegularExpression layout_pattern(R"(<!-- pgmodeler-mdm-layout: ([A-Za-z0-9+/=]+) -->)");
		const auto payload = layout_pattern.match(QString::fromUtf8(UtilsNs::loadFile(relinked_local))).captured(1);
		QVERIFY(QByteArray::fromBase64(payload.toLatin1()).contains(R"("source-file":"../relinked/owner.dbm")"));
		edit_source([](QDialog *, QLineEdit *field) {
			QCOMPARE(field->text(), QDir::toNativeSeparators("../relinked/owner.dbm"));
		});
		save_source_path(QDir::toNativeSeparators(source_file));
		QCOMPARE(source_link(), saved_path);
		QCOMPARE(local_model->getDatabaseModel()->getSourceCode(SchemaParser::SqlCode), original_definition);
	}
	QVERIFY(QFile::remove(source_file));
	DatabaseModel loaded;
	loaded.createSystemObjects(false);
	loaded.loadModel(local_file);
	auto *restored = loaded.getTable("public.std_user");
	QVERIFY(Mdm::isExternal(restored));
	QCOMPARE(restored->getDiagramLayout().external_table->source_file, QDir::cleanPath(source_file));
	QCOMPARE(restored->getDiagramLayout().external_table->source_table, QStringLiteral("public.std_user"));
	QCOMPARE(restored->getDiagramDescription(), QStringLiteral("New diagram"));
	QCOMPARE(restored->getColumn(0)->getDiagramDescription(), QStringLiteral("New key"));
	QVERIFY(loaded.getTable("public.device")->getConstraint(reference->getName())->getReferencedTable() == restored);

	auto *collision = new Column;
	collision->setName("new_reporter");
	collision->setType(PgSqlType("integer"));
	local->addColumn(collision);
	const Mdm::ExternalIdentity replacement {{}, "category", "new", Mdm::TableKind::Dictionary};
	const int before = operations->getCurrentIndex();
	const auto error = Mdm::applyExternalEdit(model, operations, external, replacement, "New diagram", "New key");
	QVERIFY2(error.contains("already in use"), qPrintable(error));
	QCOMPARE(operations->getCurrentIndex(), before);
	QCOMPARE(external->getName(), QStringLiteral("std_user"));
	QVERIFY(!external->getDiagramLayout().external_table->source_file.isEmpty());
	local->removeObject(collision);
	delete collision;

	const auto applied = Mdm::applyExternalEdit(model, operations, external, replacement, "New diagram", "New key");
	QVERIFY2(applied.isEmpty(), qPrintable(applied));
	const auto verify_edit = [&]() {
		QCOMPARE(model->getTable("public.category_d"), external);
		QVERIFY(external->getDiagramLayout().external_table->source_file.isEmpty());
		QCOMPARE(external->getColumn(0)->getName(), QStringLiteral("new_"));
		QVERIFY(external->getColumn(0)->getType().isExactTo(PgSqlType("integer")));
		QCOMPARE(local->getConstraint("dev_new_reporter"), reference);
		QVERIFY(local->getIndex(Mdm::foreignKeyIndexName(reference->getName())));
		QVERIFY(local->getColumn("new_reporter")->getType().isExactTo(PgSqlType("integer")));
		QCOMPARE(Mdm::describeForeignKey(reference)->role, QStringLiteral("reporter"));
		QVERIFY(!Mdm::describeForeignKey(reference)->mandatory);
		QCOMPARE(dependent->getConstraint("tic_new__owner"), ownership);
		QVERIFY(dependent->getIndex(Mdm::foreignKeyIndexName(ownership->getName())));
		QVERIFY(dependent->getColumn("new__owner")->getType().isExactTo(PgSqlType("integer")));
		QCOMPARE(Mdm::describeForeignKey(ownership)->kind, Mdm::Kind::Ownership);
		QVERIFY(Mdm::describeForeignKey(ownership)->mandatory);
		QCOMPARE(translation->getConstraint(Mdm::translationForeignKeyName("dev", "new_created")), translation_fk);
		QVERIFY(translation->getIndex(Mdm::foreignKeyIndexName(translation_fk->getName())));
		QVERIFY(translation->getColumn("new_created")->getType().isExactTo(PgSqlType("integer")));
	};
	verify_edit();
	operations->undoOperation();
	QCOMPARE(model->getTable("public.std_user"), external);
	QCOMPARE(external->getColumn(0)->getName(), QStringLiteral("stdusr_"));
	QVERIFY(!external->getDiagramLayout().external_table->source_file.isEmpty());
	QCOMPARE(local->getConstraint("dev_stdusr_reporter"), reference);
	QVERIFY(local->getColumn("stdusr_reporter")->getType().isExactTo(PgSqlType("bigint")));
	QCOMPARE(dependent->getConstraint("tic_stdusr__owner"), ownership);
	QCOMPARE(translation->getConstraint(Mdm::translationForeignKeyName("dev", "stdusr_created")), translation_fk);
	QVERIFY(translation->getColumn("stdusr_created")->getType().isExactTo(PgSqlType("bigint")));
	operations->redoOperation();
	verify_edit();
}
catch(Exception &failure)
{
	QFAIL(qPrintable(failure.getExceptionsText()));
}

void ModelWidgetTest::createsManualExternalAndPreservesItsPath() try
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	auto *action = widget.findChild<QAction *>("mdm_new_external");
	QVERIFY(action);
	const QStringList types {"bigint", "integer", "smallint", "bigint"};
	const QStringList suffixes {"", "_d", "_e", "_r"};
	const QStringList mnemonics {"bus", "dic", "enu", "reg"};
	for(int idx = 0; idx < types.size(); ++idx)
	{
		const auto name = QStringLiteral("externalItem%1").arg(idx);
		const auto path = idx ? QStringLiteral("cusatr") : QString();
		QTimer::singleShot(0, &widget, [&]() {
			auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			const auto close = qScopeGuard([&]() { if(form && form->isVisible()) form->reject(); });
			QVERIFY(form);
			QVERIFY(externalDescriptionFollowsType(form));
			auto *ok = form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
			form->findChild<QLineEdit *>("mdm_external_name")->setText(name);
			form->findChild<QLineEdit *>("mdm_external_mnemonic")->setText("A1b");
			form->findChild<QLineEdit *>("mdm_external_path")->setText("cu");
			ok->click();
			QVERIFY(form->isVisible());
			form->findChild<QLineEdit *>("mdm_external_mnemonic")->setText(mnemonics[idx]);
			ok->click();
			QVERIFY(form->isVisible());
			form->findChild<QLineEdit *>("mdm_external_path")->setText(path);
			form->findChild<QComboBox *>("mdm_external_type")->setCurrentIndex(idx);
			ok->click();
		});
		action->trigger();
		const auto qualified = QStringLiteral("public.") + (path.isEmpty() ? QString() : path + '_') + name + suffixes[idx];
		auto *external = model->getTable(qualified);
		QVERIFY(Mdm::isExternal(external));
		QVERIFY(external->isSQLDisabled());
		auto *view = static_cast<TableView *>(external->getOverlyingObject());
		for(auto *item : view->childItems())
			if(auto *label = dynamic_cast<TextPolygonItem *>(item))
				QVERIFY(!label->isVisible() || label->polygon().isEmpty());
		const auto footer_right = view->sceneBoundingRect().bottomRight() - QPointF(8, 8);
		QVERIFY(!view->catalogIconAt(footer_right) && !view->translationControlAt(footer_right));
		QCOMPARE(external->getColumnCount(), 1u);
		QCOMPARE(external->getColumn(0)->getName(), path + mnemonics[idx] + '_');
		QVERIFY(external->getColumn(0)->getType().isExactTo(PgSqlType(types[idx])));
	}
	const auto root_error = Mdm::configureDefaultRoots(model, widget.getOperationList(), model->getSchema("public"), {{{}, "standard", "std"}});
	QVERIFY2(root_error.isEmpty(), qPrintable(root_error));
	QVERIFY(model->getTable("public.externalItem0"));
	QVERIFY(model->getTable("public.cusatr_externalItem1_d"));
}

catch(Exception &failure)
{
	QFAIL(qPrintable(failure.getExceptionsText()));
}

void ModelWidgetTest::targetsClickedRelationshipWithoutReplacingSelection() try
{
	ModelWidget widget;
	widget.resize(1000, 770);
	widget.show();
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	auto *group = addExternalTestModule(model, "group_m", "grp_", "integer", {80, 110});
	auto *member = addExternalTestModule(model, "grp_member", "grpmem_", "bigint", {480, 110});
	auto *local = addExternalTestModule(model, "ticket", "tic_", "bigint", {80, 330});
	auto *target = addExternalTestModule(model, "customer", "cus_", "bigint", {480, 330});
	QTimer::singleShot(0, &widget, []() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		const auto close = qScopeGuard([&]() { if(form && form->isVisible()) form->reject(); });
		QVERIFY(form);
		form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
	});
	QVERIFY(Mdm::connectModules(&widget, model, widget.getOperationList(), Mdm::Kind::Reference, local, target));
	auto *fk = local->getConstraint("tic_cus_");
	QVERIFY(fk);
	auto *line = model->getRelationship(local, target, fk);
	QVERIFY(line);
	auto *line_view = dynamic_cast<RelationshipView *>(line->getOverlyingObject());
	auto *member_view = dynamic_cast<BaseTableView *>(member->getOverlyingObject());
	auto *group_view = dynamic_cast<BaseTableView *>(group->getOverlyingObject());
	QVERIFY(line_view && member_view && group_view);
	auto *scene = widget.getScene();
	const auto viewport = widget.findChild<QGraphicsView *>();
	QVERIFY(viewport);
	viewport->centerOn(320, 220);
	const auto middle = [](const std::vector<QPointF> &points) {
		QLineF longest;
		for(size_t idx = 1; idx < points.size(); ++idx)
		{
			const QLineF segment(points[idx - 1], points[idx]);
			if(segment.length() > longest.length())
				longest = segment;
		}
		return longest.center();
	};
	QTRY_VERIFY(scene->moduleMembershipRoute(member_view).size() >= 2);
	QTRY_VERIFY(line_view->getDiagramRoute().size() >= 2);
	const auto membership = viewport->mapFromScene(middle(scene->moduleMembershipRoute(member_view)));
	const auto physical = viewport->mapFromScene(middle(line_view->getDiagramRoute()));
	QVERIFY(viewport->viewport()->rect().contains(membership));
	QVERIFY(viewport->viewport()->rect().contains(physical));
	auto *membership_item = scene->moduleMembershipItem(member_view);
	QVERIFY(membership_item);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, membership);
	QVERIFY(!membership_item->isSelected());
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, membership);
	QVERIFY(!membership_item->isSelected());
	group_view->setSelected(true);
	QTRY_COMPARE(widget.getSelectedObjects(), (std::vector<BaseObject *>{group}));
	bool physical_menu = false, membership_menu = false, prior_selection = false;
	QTimer inspect;
	QObject::connect(&inspect, &QTimer::timeout, &widget, [&]() {
		auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
		if(!menu)
			return;
		prior_selection = group_view->isSelected() && !line_view->isSelected() && !membership_item->isSelected();
		if(menu->objectName() == "mdm_membership_menu")
			membership_menu = true;
		else
			for(auto *action : menu->actions())
				if(action->data().value<void *>() == static_cast<BaseObject *>(line))
					physical_menu = true;
		menu->hide();
	});
	inspect.start(10);
	QTest::mouseClick(viewport->viewport(), Qt::RightButton, Qt::NoModifier, physical);
	QTRY_VERIFY(physical_menu);
	QVERIFY(prior_selection);
	QTRY_COMPARE(widget.getSelectedObjects(), (std::vector<BaseObject *>{group}));
	QTest::mouseClick(viewport->viewport(), Qt::RightButton, Qt::NoModifier, membership);
	QTRY_VERIFY(membership_menu);
	QVERIFY(prior_selection && !membership_item->isSelected());
	QVERIFY(group_view->isSelected());
}
catch(Exception &failure)
{
	QFAIL(qPrintable(failure.getExceptionsText()));
}

void ModelWidgetTest::continuousEffectivityRoundTrip_data()
{
	QTest::addColumn<QString>("suffix");
	QTest::addColumn<QString>("type");
	QTest::addColumn<bool>("required_start");
	QTest::newRow("date with required last expiry") << QString("Date") << QString("date") << false;
	QTest::newRow("date with required start") << QString("Date") << QString("date") << true;
	QTest::newRow("dati with required last expiry") << QString("Dati") << QString("timestamptz") << false;
	QTest::newRow("dati with required start") << QString("Dati") << QString("timestamptz") << true;
}

void ModelWidgetTest::continuousEffectivityRoundTrip()
{
	QFETCH(QString, suffix);
	QFETCH(QString, type);
	QFETCH(bool, required_start);
	const auto lower = "effective" + suffix;
	const auto final = "lastExpiry" + suffix;
	const auto expiry = "expiry" + suffix;

	DatabaseModel model;
	model.createSystemObjects(true);
	const auto add_column = [](Table *table, const QString &name, const QString &column_type, bool not_null) {
		auto *column = new Column;
		column->setName(name);
		column->setType(PgSqlType(column_type));
		column->setNotNull(not_null);
		table->addColumn(column);
		return column;
	};
	const auto add_table = [&](const QString &name, const QString &id) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model.getSchema("public"));
		auto *key = add_column(table, id, "integer", true);
		auto *primary = new Constraint;
		primary->setName(id);
		primary->setConstraintType(ConstraintType::PrimaryKey);
		primary->addColumn(key, Constraint::SourceCols);
		table->addConstraint(primary);
		model.addTable(table);
		return table;
	};
	auto *owner = add_table("owner", "own_");
	auto *period = add_table("own_period", "ownper_");
	auto *ownership = add_column(period, "own__", "integer", true);
	auto *reference = new Constraint;
	reference->setName("ownper0_");
	reference->setConstraintType(ConstraintType::ForeignKey);
	reference->setReferencedTable(owner);
	reference->addColumn(ownership, Constraint::SourceCols);
	reference->addColumn(owner->getColumn("own_"), Constraint::ReferencedCols);
	reference->setActionType(ActionType::Cascade, Constraint::DeleteAction);
	period->addConstraint(reference);
	auto *start = add_column(period, lower, type, required_start);
	auto *last = add_column(period, final, type, !required_start);
	const auto key_name = "ownper_" + lower + "_au";

	QVERIFY(Mdm::verify(&model, period).repairs.join(' ').contains("effectivity"));
	auto *unique = period->getConstraint(key_name);
	QVERIFY(unique);
	QVERIFY(unique->isNullsNotDistinct());
	QCOMPARE(unique->getColumns(Constraint::SourceCols), (std::vector<Column *>{ownership, start}));
	auto *check = period->getConstraint("effectivity_ac");
	QVERIFY(check);
	QVERIFY(check->getExpression().contains(suffix == "Date" ? " <= " : " < "));
	QVERIFY(!Mdm::standardEffectivityConstraint(period));
	QVERIFY(Mdm::verify(&model, period).repairs.filter("effectivity", Qt::CaseInsensitive).isEmpty());

	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("continuous-effectivity.dbm");
	model.saveModel(filename, SchemaParser::XmlCode);
	DatabaseModel restored;
	restored.createSystemObjects(false);
	restored.loadModel(filename);
	auto *loaded = restored.getTable("public.own_period");
	QVERIFY(loaded);
	QCOMPARE(loaded->getColumn(lower)->isNotNull(), required_start);
	QCOMPARE(loaded->getColumn(final)->isNotNull(), !required_start);
	QVERIFY(loaded->getConstraint(key_name)->isNullsNotDistinct());
	QVERIFY(Mdm::verify(&restored, loaded).repairs.filter("effectivity", Qt::CaseInsensitive).isEmpty());
	auto *conflict = add_column(loaded, expiry, type, false);
	const auto verification = Mdm::verify(&restored, loaded);
	QVERIFY(verification.problems.join(' ').contains("one supported Date or Dati pair"));
	loaded->removeObject(conflict);
	delete conflict;
	auto *mixed = add_column(loaded, suffix == "Date" ? "lastExpiryDati" : "lastExpiryDate",
							 suffix == "Date" ? "timestamptz" : "date", false);
	QVERIFY(Mdm::verify(&restored, loaded).problems.join(' ').contains("one supported Date or Dati pair"));
	loaded->removeObject(mixed);
	delete mixed;
	auto *stray = add_table("stray", "ray_");
	add_column(stray, final, type, false);
	QVERIFY(Mdm::verify(&model, stray).problems.join(' ').contains("one supported Date or Dati pair"));

	ownership->setNotNull(false);
	QVERIFY(Mdm::verify(&model, period).repairs.join(' ').contains("effectivity"));
	QCOMPARE(unique->getColumns(Constraint::SourceCols), (std::vector<Column *>{start}));
	ownership->setNotNull(true);
	last->setName(expiry);
	QVERIFY(Mdm::verify(&model, period).repairs.join(' ').contains("effectivity"));
	QVERIFY(!period->getConstraint(key_name));
	QVERIFY(Mdm::standardEffectivityConstraint(period));
	QVERIFY(Mdm::verify(&model, period).repairs.filter("effectivity", Qt::CaseInsensitive).isEmpty());
	// Simulate declarative removal of the explicit bounds and then start a single-bound sequence.
	auto *exclusion = Mdm::standardEffectivityConstraint(period);
	period->removeObject(exclusion);
	delete exclusion;
	period->removeObject(check);
	delete check;
	period->removeObject(last);
	delete last;
	QVERIFY(Mdm::verify(&model, period).repairs.join(' ').contains("effectivity"));
	QCOMPARE(period->getConstraint(key_name)->getColumns(Constraint::SourceCols), (std::vector<Column *>{start}));
	QVERIFY(period->getConstraint(key_name)->isNullsNotDistinct());
	QVERIFY(Mdm::verify(&model, period).repairs.filter("effectivity", Qt::CaseInsensitive).isEmpty());
}

void ModelWidgetTest::mdmVerificationRepairsAnOpenedModel()
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("model.current.dbm");

	try
	{
		DatabaseModel model;
		model.createSystemObjects(true);
		auto *schema = model.getSchema("public");
		const auto add_table = [&](const QString &name, const QString &key_name, const QString &type) {
			auto *table = new Table;
			table->setName(name);
			table->setSchema(schema);
			auto *key = new Column;
			key->setName(key_name);
			key->setType(PgSqlType(type));
			table->addColumn(key);
			model.addTable(table);
			return table;
		};
		auto *owner = add_table("invoice", "inv_", "bigint");
		add_table("customer", "cus_", "bigint");
		auto *column = new Column;
		column->setName("cus__");
		column->setType(PgSqlType("bigint"));
		owner->addColumn(column);
		auto *old_index = new Index;
		old_index->setName("inv_customer_i");
		old_index->setIndexingType(IndexingType::Btree);
		old_index->addIndexElement(column, nullptr, nullptr, false, true, false);
		owner->addIndex(old_index);
		auto *check = new Constraint;
		check->setName("valid");
		check->setConstraintType(ConstraintType::Check);
		check->setExpression("true");
		owner->addConstraint(check);
		add_table("namespace_m", "nsp_", "integer");
		auto *dictionary = add_table("category_d", "cat_", "integer");
		auto *account = add_table("std_user", "stdusr_", "bigint");
		auto *existing = add_table("account", "acc_", "bigint");
		const auto add_primary = [](Table *table) {
			auto *primary = new Constraint;
			primary->setName(table->getColumn(0u)->getName());
			primary->setConstraintType(ConstraintType::PrimaryKey);
			primary->addColumn(table->getColumn(0u), Constraint::SourceCols);
			table->addConstraint(primary);
		};
		add_primary(account);
		add_primary(existing);
		auto *original_first = new Column;
		original_first->setName("formerFirst");
		original_first->setType(PgSqlType("integer"));
		existing->addColumn(original_first, 0);
		auto *translation = add_table("category_l", "cat_l_", "bigint");
		const auto add_column = [](Table *table, const QString &name, const QString &type, bool required) {
			auto *column = new Column;
			column->setName(name);
			column->setType(PgSqlType::parseString(type));
			column->setNotNull(required);
			table->addColumn(column);
		};
		add_column(dictionary, "name", "varchar(120)", true);
		add_column(existing, "stdusr_created", "bigint", true);
		add_column(existing, "stdusr_changed", "bigint", false);
		add_column(existing, "createdDati", "timestamptz", true);
		add_column(existing, "changedDati", "timestamptz", false);
		auto *declared_audit = new Constraint;
		declared_audit->setName("audit_created");
		declared_audit->setConstraintType(ConstraintType::ForeignKey);
		declared_audit->setReferencedTable(account);
		declared_audit->addColumn(existing->getColumn("stdusr_created"), Constraint::SourceCols);
		declared_audit->addColumn(account->getColumn(0u), Constraint::ReferencedCols);
		existing->addConstraint(declared_audit);
		model.updateTableFKRelationships(existing);
		add_column(owner, "stdusr_created", "bigint", true);
		add_column(owner, "stdusr_approver", "bigint", true);
		add_column(translation, "cat__", "integer", false);
		add_column(translation, "languageCode", "varchar(35)", false);
		add_column(translation, "name", "varchar(120)", true);
		add_column(translation, "createdDati", "timestamptz", false);
		add_column(translation, "changedDati", "timestamptz", true);
		auto *subscription = add_table("subscription", "sub_", "bigint");
		add_primary(subscription);
		add_column(subscription, "effectiveDati", "timestamptz", true);
		add_column(subscription, "expiryDati", "timestamptz", false);
		auto *no_overlap = new Constraint;
		no_overlap->setName("sub_effectivnes_e");
		no_overlap->setConstraintType(ConstraintType::Exclude);
		no_overlap->setIndexType(IndexingType::Gist);
		ExcludeElement period;
		period.setExpression("tstzrange(\"effectiveDati\", \"expiryDati\", '[)')");
		auto *overlap = Mdm::systemOperator(&model, "&&", PgSqlType("anyrange"), PgSqlType("anyrange"));
		QVERIFY(overlap);
		period.setOperator(overlap);
		no_overlap->addExcludeElement(period);
		subscription->addConstraint(no_overlap);
		add_column(subscription, "cus__", "bigint", true);
		auto *membership = add_table("cus_membership", "cusmbr_", "bigint");
		add_column(membership, "cus__", "bigint", true);
		add_column(membership, "effectiveDate", "date", false);
		add_column(membership, "expiryDate", "date", false);
		model.saveModel(filename, SchemaParser::XmlCode);

		ModelWidget widget;
		widget.getDatabaseModel()->createSystemObjects(false);
		widget.loadModel(filename);
		auto *verified = widget.getDatabaseModel();
		auto *invoice = verified->getTable("public.invoice");
		QVERIFY(invoice);
		QVERIFY(widget.isModified());
		QCOMPARE(invoice->getPrimaryKey()->getName(), QString("inv_"));
		QVERIFY(invoice->getConstraint("valid_c"));
		QVERIFY(verified->getTable("public.namespace_m")->getConstraint("empty_ac"));
		const auto fk_name = Mdm::foreignKeyConstraintName("inv", "cus__");
		auto *key = invoice->getConstraint(fk_name);
		QVERIFY(key);
		QVERIFY(key->getActionType(Constraint::DeleteAction) == ActionType::Cascade);
		QVERIFY(Mdm::foreignKeyIndex(invoice, key));
		QVERIFY(!invoice->getIndex("inv_customer_i"));
		auto *language = verified->getTable("public.category_l");
		QVERIFY(language);
		QVERIFY(language->getConstraint("cat_l_language_au"));
		QVERIFY(language->getConstraint("name_nonBlank_ac"));
		QVERIFY(!language->getConstraint("languageCode_ac"));
		QVERIFY(language->getColumn("cat__")->isNotNull());
		QVERIFY(language->getColumn("languageCode")->isNotNull());
		QVERIFY(!language->getColumn("name")->isNotNull());
		QVERIFY(language->getColumn("createdDati")->isNotNull());
		QVERIFY(!language->getColumn("changedDati")->isNotNull());
		QVERIFY(Mdm::translationOwner(language) == verified->getTable("public.category_d"));
		auto *existing_table = verified->getTable("public.account");
		QCOMPARE(existing_table->getColumn(0u)->getName(), QString("acc_"));
		QCOMPARE(existing_table->getColumn(1u)->getName(), QString("formerFirst"));
		QVERIFY(existing_table);
		std::vector<Constraint *> existing_keys;
		existing_table->getForeignKeys(existing_keys);
		QCOMPARE(existing_keys.size(), size_t(1));
		QCOMPARE(existing_keys.front()->getName(), QString("audit_created"));
		QVERIFY(!existing_table->getIndex("acc_stdusr_created_f"));
		QVERIFY(!existing_table->getIndex("acc_stdusr_changed_f"));
		QVERIFY(!invoice->getConstraint("inv_stdusr_created"));
		QCOMPARE(verified->getObjectList(ObjectType::BaseRelationship)->size(), size_t(6));
		auto *user = verified->getTable("public.std_user");
		QVERIFY(user);
		auto *audit_link = verified->getRelationship(existing_table, user, existing_keys.front());
		QVERIFY(audit_link);
		QVERIFY(!audit_link->getOverlyingObject());
		auto *existing_view = dynamic_cast<BaseTableView *>(existing_table->getOverlyingObject());
		QVERIFY(existing_view);
		QCOMPARE(existing_view->getHiddenRelsCount(), 0);
		QCOMPARE(existing_view->getExternalRelsCount(), 0);
		auto *approver_fk = invoice->getConstraint("inv_stdusr_approver");
		QVERIFY(approver_fk);
		auto *approver_link = verified->getRelationship(invoice, user, approver_fk);
		QVERIFY(approver_link);
		auto *approver_view = dynamic_cast<RelationshipView *>(approver_link->getOverlyingObject());
		QVERIFY(approver_view && approver_view->isVisible());

		widget.showMdmVerification();
		auto *dialog = widget.findChild<QDialog *>("mdm_verification_dialog");
		QVERIFY(dialog);
		QVERIFY(!dialog->isModal());
		auto *tabs = dialog->findChild<QTabWidget *>();
		QVERIFY(tabs);
		QCOMPARE(tabs->count(), 2);
		auto *report = tabs->findChild<QPlainTextEdit *>("mdm_verification_problems");
		auto *repairs = tabs->findChild<QPlainTextEdit *>("mdm_verification_repairs");
		QVERIFY(report);
		QVERIFY(!report->toPlainText().contains("language codes"));
		QVERIFY(repairs && repairs->toPlainText().contains(fk_name));
		QVERIFY(repairs->toPlainText().contains("inv_customer_i"));
		QVERIFY(repairs->toPlainText().contains("valid_c"));
		QVERIFY(repairs->toPlainText().contains("Made column name nullable"));
		QVERIFY(repairs->toPlainText().contains("Renamed constraint sub_effectivnes_e to sub_noOverlap_ae."));
		auto *verified_subscription = verified->getTable("public.subscription");
		QVERIFY(verified_subscription);
		auto *effectivity = Mdm::standardEffectivityConstraint(verified_subscription);
		QVERIFY(effectivity);
		QCOMPARE(effectivity->getExcludeElements().size(), size_t(1));
		QVERIFY(!effectivity->getExcludeElement(0).getColumn());
		auto *verified_membership = verified->getTable("public.cus_membership");
		QVERIFY(verified_membership);
		auto *membership_overlap = verified_membership->getConstraint("cusmbr_noOverlap_ae");
		QVERIFY(membership_overlap);
		QCOMPARE(membership_overlap->getExcludeElements().size(), size_t(2));
		QCOMPARE(membership_overlap->getExcludeElement(0).getColumn(), verified_membership->getColumn("cus__"));
		QVERIFY(verified->getExtension("btree_gist"));
		QCOMPARE(widget.getOperationList()->getCurrentSize(), 0u);
		QVERIFY(repairs->toPlainText().contains("cusmbr_noOverlap_ae"));
		QVERIFY(repairs->toPlainText().contains("inv_stdusr_approver"));
		QVERIFY(!repairs->toPlainText().contains("stdusr_created"));
		QVERIFY(!repairs->toPlainText().contains("stdusr_changed"));
		tabs->setCurrentWidget(repairs);
		widget.showMdmVerification();
		QCOMPARE(widget.findChildren<QDialog *>("mdm_verification_dialog").size(), 1);
		widget.setModified(false);
		auto *buttons = dialog->findChild<QDialogButtonBox *>();
		QVERIFY(buttons);
		for(auto *button : buttons->buttons())
			if(buttons->buttonRole(button) == QDialogButtonBox::ActionRole)
				button->click();
		QVERIFY(!widget.isModified());
		QCOMPARE(tabs->currentWidget(), repairs);
		QVERIFY(tabs->tabText(1).contains("(0)"));
		QVERIFY(repairs->toPlainText().contains("No changes were applied"));
		QVERIFY(!report->toPlainText().contains("language codes"));
		dialog->close();

		const auto saved_file = directory.filePath("verified.dbm");
		widget.saveModel(saved_file);
		ModelWidget reopened;
		reopened.getDatabaseModel()->createSystemObjects(false);
		reopened.loadModel(saved_file);
		QVERIFY(!reopened.isModified());
		auto *reopened_table = reopened.getDatabaseModel()->getTable("public.subscription");
		QVERIFY(reopened_table);
		auto *reopened_effectivity = Mdm::standardEffectivityConstraint(reopened_table);
		QVERIFY(reopened_effectivity);
		QCOMPARE(reopened_effectivity->getSourceCode(SchemaParser::SqlCode), effectivity->getSourceCode(SchemaParser::SqlCode));

		DatabaseModel original;
		original.createSystemObjects(false);
		original.loadModel(filename);
		auto *original_invoice = original.getTable("public.invoice");
		QVERIFY(!original_invoice->getPrimaryKey());
		QVERIFY(original_invoice->getIndex("inv_customer_i"));

		auto *category = verified->getTable("public.category_d");
		auto *name = category->getColumn("name");
		QVERIFY(name->isNotNull());
		auto *history = widget.getOperationList();
		const auto maximum_history = history->getMaximumSize();
		const auto restore_limit = qScopeGuard([&]() { OperationList::setMaximumSize(maximum_history); });
		OperationList::setMaximumSize(2);
		history->registerObject(name, Operation::ObjModified, -1, category);
		name->setNotNull(false);
		QVERIFY(!widget.repairMdm(category).repairs.isEmpty());
		QVERIFY(name->isNotNull());
		QCOMPARE(history->getCurrentIndex(), 2);
		history->undoOperation();
		QVERIFY(!name->isNotNull());
		history->undoOperation();
		QVERIFY(name->isNotNull());
	}
	catch(Exception &error)
	{
		QFAIL(qPrintable(error.getExceptionsText()));
	}
}

void ModelWidgetTest::mdmVerificationReportsModuleIdentityConflicts()
{
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	auto *schema = model->getSchema("public");
	auto *other_schema = new Schema;
	other_schema->setName("archive");
	model->addSchema(other_schema);
	const auto add_module = [&](Schema *target, const QString &name, const QString &key_name, const QString &type) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(target);
		auto *key = new Column;
		key->setName(key_name);
		key->setType(PgSqlType(type));
		key->setNotNull(true);
		table->addColumn(key);
		model->addTable(table);
		return table;
	};
	auto *dictionary = add_module(schema, "lab_status_d", "labsts_", "integer");
	auto *enumeration = add_module(schema, "lab_status_e", "labste_", "smallint");
	auto *duplicate_mnemonic = add_module(schema, "lab_priority_m", "labsts_", "integer");
	auto *other_path = add_module(schema, "wrk_status_m", "wrksts_", "integer");
	auto *other_case = add_module(schema, "lab_sTatus_m", "labstx_", "integer");
	auto *other_schema_module = add_module(other_schema, "lab_status_m", "labsts_", "integer");
	auto *translatable = add_module(schema, "lab_note", "labnot_", "bigint");
	add_module(schema, "lab_note_l", "labnot_l_", "bigint");

	widget.verifyMdm();
	widget.showMdmVerification();
	auto *report = widget.findChild<QPlainTextEdit *>("mdm_verification_problems");
	QVERIFY(report);
	const auto problems = report->toPlainText();
	QCOMPARE(problems.count("The module name status is shared"), 2);
	QCOMPARE(problems.count("The full mnemonic labsts is shared"), 2);
	QVERIFY(!dictionary->getPrimaryKey());
	QVERIFY(!enumeration->getPrimaryKey());
	QVERIFY(!duplicate_mnemonic->getPrimaryKey());

	for(auto *table : {other_path, other_case, other_schema_module, translatable})
		QVERIFY(table->getPrimaryKey());
	QCOMPARE(Mdm::findModuleByName(model, schema, "wrk", "status"), other_path);
	QCOMPARE(Mdm::findModuleByName(model, other_schema, "lab", "status"), other_schema_module);
}

void ModelWidgetTest::togglesAndPersistsPhysicalRootVisibility()
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("model.current.dbm");
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(true);
	const auto add_namespace = [&](const QString &name, const QString &id, const QPointF &position) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model->getSchema("public"));
		table->setPosition(position);
		auto *column = new Column;
		column->setName(id + '_');
		column->setType(PgSqlType("integer"));
		column->setNotNull(true);
		table->addColumn(column);
		auto *primary = new Constraint;
		primary->setName(column->getName());
		primary->setConstraintType(ConstraintType::PrimaryKey);
		primary->addColumn(column, Constraint::SourceCols);
		table->addConstraint(primary);
		auto *empty = new Constraint;
		empty->setName(id + "_empty_ac");
		empty->setConstraintType(ConstraintType::Check);
		empty->setExpression("false");
		table->addConstraint(empty);
		model->addTable(table);
		return table;
	};
	auto *table = add_namespace("standard_m", "std", {150, 150});
	add_namespace("std_child_m", "stdcld", {410, 200});
	widget.resize(700, 500);
	widget.show();

	auto *view = dynamic_cast<TableView *>(table->getOverlyingObject());
	QVERIFY(view && view->isVisible());
	auto *viewport = widget.getViewport();
	viewport->centerOn(view);
	QCoreApplication::processEvents();
	auto *diagram = qobject_cast<ObjectsScene *>(view->scene());
	QVERIFY(diagram);
	diagram->refreshModuleMemberships();
	QCOMPARE(diagram->moduleMemberships().size(), 1);
	const auto bounds = view->sceneBoundingRect();
	QPoint click;
	for(int y = 1; y < 25 && click.isNull(); ++y)
		for(int x = 1; x < 35 && click.isNull(); ++x)
		{
			const auto position = bounds.bottomRight() - QPointF(x, y);
			const auto pixel = viewport->mapFromScene(position);
			if(view->rootVisibilityControlAt(viewport->mapToScene(pixel - QPoint(2, 2))) &&
			   view->rootVisibilityControlAt(viewport->mapToScene(pixel + QPoint(2, 2))))
				click = pixel;
		}
	QVERIFY(!click.isNull() && viewport->viewport()->rect().contains(click));
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, click);
	QVERIFY(Mdm::isRootHidden(table));
	QVERIFY(!view->isVisible());
	QVERIFY(diagram->moduleMemberships().isEmpty());
	QCOMPARE(Mdm::rootModules(model).size(), size_t(1));

	widget.getOperationList()->undoOperation();
	QVERIFY(view->isVisible());
	widget.getOperationList()->redoOperation();
	QVERIFY(!view->isVisible());
	widget.saveModel(filename);

	ModelWidget reopened;
	reopened.getDatabaseModel()->createSystemObjects(false);
	reopened.loadModel(filename);
	auto *loaded_model = reopened.getDatabaseModel();
	auto *loaded = loaded_model->getTable("public.standard_m");
	QVERIFY(loaded && Mdm::isRootHidden(loaded));
	QVERIFY(!dynamic_cast<TableView *>(loaded->getOverlyingObject())->isVisible());
	int enabled_operations = 0;
	QTimer::singleShot(0, &reopened, [&]() {
		if(auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
		{
			for(auto *button : form->findChildren<QPushButton *>())
				if(button->isEnabled() && (button->text() == "Reset" || button->text() == "Update"))
					++enabled_operations;
			form->reject();
		}
	});
	QVERIFY(Mdm::showProjectionDialog(&reopened, directory.path()).isEmpty());
	QCOMPARE(enabled_operations, 2);

	bool showed_root = false;
	QTimer::singleShot(0, &reopened, [&]() {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!form)
			return;
		const auto close = qScopeGuard([&] { if(form->result() != QDialog::Accepted) form->reject(); });
		auto *roots = form->findChild<QTableWidget *>("mdm_root_modules");
		QVERIFY(roots);
		QCOMPARE(roots->rowCount(), 1);
		QCOMPARE(roots->item(0, 0)->text(), QStringLiteral("public.standard_m"));
		QCOMPARE(roots->item(0, 1)->text(), QStringLiteral("std"));
		QVERIFY(!(roots->item(0, 1)->flags() & Qt::ItemIsEditable));
		QCOMPARE(roots->item(0, 2)->checkState(), Qt::Unchecked);
		roots->item(0, 2)->setCheckState(Qt::Checked);
		form->findChild<QPushButton *>("accept_btn")->click();
		showed_root = form->result() == QDialog::Accepted;
	});
	reopened.showObjectForm(ObjectType::Database, loaded_model);
	QVERIFY(showed_root);
	QVERIFY(!Mdm::isRootHidden(loaded));
	QVERIFY(dynamic_cast<TableView *>(loaded->getOverlyingObject())->isVisible());
}

void ModelWidgetTest::migrationProjectionShowsSavedSettingsAndReport_data()
{
	QTest::addColumn<QString>("filename");
	QTest::addColumn<QString>("default_operation");
	QTest::newRow("current") << QString("agn.current.dbm") << QString("Reset");
	QTest::newRow("changes") << QString("agn.changes.dbm") << QString("Update");
	QTest::newRow("legacy current") << QString("current.dbm") << QString("Reset");
}

void ModelWidgetTest::migrationProjectionShowsSavedSettingsAndReport()
{
	QFETCH(QString, filename);
	QFETCH(QString, default_operation);
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	ModelWidget widget;
	const QJsonObject settings{
		{"project", "reference"}, {"baseline", "000000000001"},
		{"connection", QJsonObject{{"database", "mdm_projection_test"}}},
		{"report", QJsonObject{{"severity", "Info"}, {"operation", "update"}}}
	};
	widget.getDatabaseModel()->setMigrationProjection(settings);
	widget.saveModel(directory.filePath(filename), false);
	bool verified = false;
	QTimer::singleShot(0, &widget, [&] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!dialog)
			return;
		const auto close = qScopeGuard([&] { dialog->reject(); });
		auto *tabs = dialog->findChild<QTabWidget *>();
		QVERIFY(tabs);
		QCOMPARE(tabs->count(), 2);
		QString selected_operation;
		for(auto *button : tabs->widget(0)->findChildren<QPushButton *>())
			if(button->text() == "Reset" || button->text() == "Update")
			{
				QVERIFY(!button->isEnabled());
				if(button->isDefault())
					selected_operation = button->text();
			}
		QCOMPARE(selected_operation, default_operation);
		auto *report = tabs->widget(1)->findChild<QPlainTextEdit *>();
		if(!report)
			report = qobject_cast<QPlainTextEdit *>(tabs->widget(1));
		QVERIFY(report && report->toPlainText().contains("update"));
		const auto fields = tabs->widget(0)->findChildren<QLineEdit *>();
		QVERIFY(std::any_of(fields.begin(), fields.end(), [](const QLineEdit *field) {
			return field->text() == "mdm_projection_test";
		}));
		verified = true;
	});
	QVERIFY(Mdm::showProjectionDialog(&widget, directory.path()).isEmpty());
	QVERIFY(verified);
	QCOMPARE(widget.getDatabaseModel()->getMigrationProjection(), settings);
}

void ModelWidgetTest::changeRegisterPanelEditsAndRestoresTables()
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("model.changes.dbm");
	DatabaseModel seed;
	seed.createSystemObjects(true);
	auto *table = new Table;
	table->setName("invoice");
	table->setSchema(seed.getSchema("public"));
	auto *column = new Column;
	column->setName("label");
	column->setType(PgSqlType("text"));
	table->addColumn(column);
	auto *index = new Index;
	index->setName("invoice_label_i");
	index->setIndexingType(IndexingType(IndexingType::Btree));
	index->addIndexElement(column, nullptr, nullptr, false, true, false);
	table->addIndex(index);
	auto *check = new Constraint;
	check->setName("invoice_label_c");
	check->setConstraintType(ConstraintType::Check);
	check->setExpression("label <> ''");
	table->addConstraint(check);
	seed.addTable(table);
	seed.saveModel(filename, SchemaParser::XmlCode);

	MainWindow window;
	window.initMainWindow();
	QString warning;
	QTimer modal_guard;
	connect(&modal_guard, &QTimer::timeout, &window, [&] {
		if(auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
		{
			warning = message->text();
			message->reject();
		}
	});
	modal_guard.start(10);
	window.loadModel(filename);
	QVERIFY2(warning.isEmpty(), qPrintable(warning));
	window.show();
	auto *model = window.getCurrentModel();
	QVERIFY(model);
	auto *live = model->getDatabaseModel()->getTable("public.invoice");
	QVERIFY(live);
	live->setName("revisedInvoice");
	auto &reg = model->getDatabaseModel()->getChangeRegister();
	reg.refresh();
	const auto rename_created = reg.entries(false).constFirst().created_at;
	QVERIFY(rename_created.isValid());
	QCOMPARE(rename_created.timeSpec(), Qt::UTC);
	QCOMPARE(rename_created.time().second(), 0);
	QCOMPARE(rename_created.time().msec(), 0);
	const auto free = reg.addInstruction("Normalize old records.");
	const auto free_created = reg.entries(false).constLast().created_at;
	QVERIFY(free_created.isValid());
	QCOMPARE(reg.entries(false).constLast().instruction_changed_at, free_created);
	model->setModified(true);

	auto *button = window.findChild<QPushButton *>("change_register_btn");
	auto *panel = window.findChild<QWidget *>("mdm_change_register_panel");
	QVERIFY(button && panel);
	button->click();
	QTRY_VERIFY(panel->isVisible());
	auto *cards = panel->findChild<QListWidget *>("mdm_register_cards");
	QVERIFY(cards);
	QTRY_COMPARE(cards->count(), 2);

	auto *instruction_card = cards->itemWidget(cards->item(1));
	QVERIFY(instruction_card);
	QTest::mouseClick(instruction_card, Qt::LeftButton, Qt::NoModifier, instruction_card->rect().center());
	QCOMPARE(cards->currentRow(), 1);
	auto *up = panel->findChild<QToolButton *>("mdm_register_move_up");
	QVERIFY(up && up->isEnabled());
	up->click();
	QCOMPARE(cards->item(0)->data(Qt::UserRole).toString(), free);

	cards->setCurrentRow(1);
	bool saw_details = false;
	QTimer::singleShot(0, &window, [&] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!dialog)
			return;
		const auto cancel = qScopeGuard([&] { if(!saw_details) dialog->reject(); });
		auto *details = dialog->findChild<QPlainTextEdit *>("mdm_register_change_details");
		auto *instruction = dialog->findChild<QPlainTextEdit *>("mdm_register_instruction");
		QVERIFY(details && instruction);
		QVERIFY(details->toPlainText().contains("public.invoice"));
		QVERIFY(details->toPlainText().contains("revisedInvoice"));
		QVERIFY(details->toPlainText().contains("Entry created on "));
		QVERIFY(details->toPlainText().contains("Instruction last changed on —"));
		instruction->setPlainText("Preserve the invoice history.");
		saw_details = true;
		dialog->accept();
	});
	auto *rename_card = cards->itemWidget(cards->item(1));
	QVERIFY(rename_card);
	QTest::mouseDClick(rename_card, Qt::LeftButton, Qt::NoModifier, rename_card->rect().center());
	QVERIFY(saw_details);
	QCOMPARE(reg.entries(false).at(1).instruction, QString("Preserve the invoice history."));
	QCOMPARE(reg.entries(false).at(1).created_at, rename_created);
	const auto rename_instruction_changed = reg.entries(false).at(1).instruction_changed_at;
	QVERIFY(rename_instruction_changed.isValid());
	QCOMPARE(rename_instruction_changed.timeSpec(), Qt::UTC);
	QCOMPARE(rename_instruction_changed.time().second(), 0);
	QCOMPARE(reg.entries(false).constFirst().created_at, free_created);
	model->getDatabaseModel()->saveModel(filename, SchemaParser::XmlCode);
	DatabaseModel reopened;
	reopened.createSystemObjects(false);
	reopened.loadModel(filename);
	const auto reopened_entries = reopened.getChangeRegister().entries(false);
	QCOMPARE(reopened_entries.size(), 2);
	QCOMPARE(reopened_entries.at(0).id, free);
	QCOMPARE(reopened_entries.at(0).instruction_changed_at, free_created);
	QCOMPARE(reopened_entries.at(1).created_at, rename_created);
	QCOMPARE(reopened_entries.at(1).instruction_changed_at, rename_instruction_changed);
	auto *status = cards->itemWidget(cards->item(1))->findChild<QLabel *>("mdm_register_instruction_badge");
	QVERIFY(status && status->text() == "Migration instruction added");
	QVERIFY(!panel->findChild<QAbstractButton *>("mdm_register_clear"));
	QVERIFY(up->text().isEmpty());

	auto *free_card = cards->itemWidget(cards->item(0));
	QVERIFY(!free_card->findChild<QToolButton *>("mdm_register_remove"));
	cards->setCurrentRow(0);
	QTimer::singleShot(0, &window, [] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if(!dialog)
			return;
		auto cancel = qScopeGuard([&] { dialog->reject(); });
		auto *details = dialog->findChild<QPlainTextEdit *>("mdm_register_change_details");
		QVERIFY(details);
		QVERIFY(details->toPlainText().contains("Entry created on "));
		QVERIFY(!details->toPlainText().contains("Instruction last changed on —"));
		auto *remove = dialog->findChild<QPushButton *>("mdm_register_remove");
		QVERIFY(remove);
		cancel.dismiss();
		remove->click();
	});
	QTest::mouseDClick(free_card, Qt::LeftButton, Qt::NoModifier, free_card->rect().center());
	QCOMPARE(cards->count(), 1);
	QCOMPARE(reg.entries(false).at(0).instruction, QString("Preserve the invoice history."));

	auto *db = model->getDatabaseModel();
	const auto restored_name = live->getSignature();
	db->removeTable(live);
	model->setModified(true);
	QTRY_COMPARE(reg.entries(false).at(0).kind, QString("delete-table"));
	QTRY_COMPARE(cards->count(), 1);
	auto *deleted = cards->itemWidget(cards->item(0));
	QVERIFY(deleted);
	int names = 0;
	for(auto *label : deleted->findChildren<QLabel *>())
		names += label->text() == restored_name;
	QCOMPARE(names, 1);
	auto *restore = deleted->findChild<QToolButton *>("mdm_register_restore");
	QVERIFY(restore && restore->isEnabled());
	restore->click();
	QVERIFY2(warning.isEmpty(), qPrintable(warning));
	auto *restored = db->getTable(restored_name);
	QVERIFY(restored);
	QVERIFY(restored->getIndex("invoice_label_i"));
	QCOMPARE(restored->getIndexCount(), 1u);
	QVERIFY(restored->getConstraint("invoice_label_c"));
	QCOMPARE(reg.entries(false).at(0).kind, QString("rename-table"));

	auto *objects = window.findChild<QPushButton *>("objects_btn");
	QVERIFY(objects);
	objects->click();
	QVERIFY(!panel->isVisible());
	QVERIFY(!button->isChecked());
	model->setModified(false);
}

void ModelWidgetTest::changeRegisterRestoresMainAndLanguageTablesTogether()
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("model.changes.dbm");
	DatabaseModel seed;
	seed.createSystemObjects(true);
	const auto create_table = [&](const QString &name, const QString &key_name, const QString &type) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(seed.getSchema("public"));
		auto *column = new Column;
		column->setName(key_name);
		column->setType(PgSqlType(type));
		column->setNotNull(true);
		table->addColumn(column);
		auto *key = new Constraint;
		key->setName(key_name);
		key->setConstraintType(ConstraintType::PrimaryKey);
		key->addColumn(column, Constraint::SourceCols);
		table->addConstraint(key);
		return table;
	};
	const auto add_column = [](Table *table, const QString &name, const QString &type) {
		auto *column = new Column;
		column->setName(name);
		column->setType(PgSqlType::parseString(type));
		table->addColumn(column);
		return column;
	};
	auto *main = create_table("closeReason_e", "cre_", "smallint");
	add_column(main, "code", "text")->setNotNull(true);
	add_column(main, "label", "varchar(60)")->setNotNull(true);
	add_column(main, "description", "varchar(2000)");
	seed.addTable(main);
	auto *language = create_table("closeReason_l", "cre_l_", "bigint");
	auto *owner_key = add_column(language, "cre__", "smallint");
	owner_key->setNotNull(true);
	add_column(language, "languageCode", "varchar(35)")->setNotNull(true);
	add_column(language, "label", "varchar(60)");
	add_column(language, "description", "varchar(2000)");
	Mdm::addTranslationOwnerKey(&seed, language, main, owner_key);
	seed.addTable(language);
	const auto main_name = main->getSignature();
	const auto language_name = language->getSignature();
	auto &original = seed.getChangeRegister();
	original.enable(filename);
	language->getColumn("description")->setType(PgSqlType::parseString("varchar(1800)"));
	original.refresh();
	for(const auto &row : original.entries(false))
		original.setInstruction(row.id, "Preserve translated descriptions.");

	// Older drafts saved the owner index and detached the FK before recording the deletion.
	auto *owner_fk = language->getConstraint("cre_l0__");
	language->removeObject(owner_fk);
	seed.updateTableFKRelationships(language);
	delete owner_fk;
	seed.removeTable(language);
	seed.removeTable(main);
	delete language;
	delete main;
	QVERIFY(!seed.getTable(main_name) && !seed.getTable(language_name));
	seed.saveModel(filename, SchemaParser::XmlCode);

	MainWindow window;
	window.initMainWindow();
	QString warning;
	QTimer modal_guard;
	connect(&modal_guard, &QTimer::timeout, &window, [&] {
		if(auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
		{
			warning = message->text();
			message->reject();
		}
	});
	modal_guard.start(10);
	window.loadModel(filename);
	QVERIFY2(warning.isEmpty(), qPrintable(warning));
	window.show();
	auto *model = window.getCurrentModel();
	QVERIFY(model);
	auto *db = model->getDatabaseModel();
	auto &reg = db->getChangeRegister();
	window.findChild<QPushButton *>("change_register_btn")->click();
	auto *cards = window.findChild<QListWidget *>("mdm_register_cards");
	QVERIFY(cards);
	QTRY_COMPARE(cards->count(), 2);
	QToolButton *restore = nullptr;
	for(int i = 0; i < cards->count(); ++i)
	{
		const auto id = cards->item(i)->data(Qt::UserRole).toString();
		auto *action = cards->itemWidget(cards->item(i))->findChild<QToolButton *>("mdm_register_restore");
		if(reg.canRestoreTable(id))
			restore = action;
		else
		{
			QVERIFY(!action);
			QVERIFY(!reg.restoreTable(id));
		}
	}
	QVERIFY(restore);
	restore->click();
	QVERIFY2(warning.isEmpty(), qPrintable(warning));
	main = db->getTable(main_name);
	language = db->getTable(language_name);
	QVERIFY(main && language);
	QCOMPARE(main->getColumnCount(), 4u);
	QVERIFY(main->getColumn("code") && main->getColumn("label") && main->getColumn("description"));
	QVERIFY(language->getColumn("label") && language->getColumn("description"));
	QVERIFY(!language->getColumn("label")->isNotNull());
	QCOMPARE(language->getColumn("description")->getType().getLength(), 1800u);
	QCOMPARE(Mdm::languageExtensionOf(main), language);
	auto *fk = language->getConstraint("cre_l0__");
	QVERIFY(fk && Mdm::foreignKeyIndex(language, fk));
	QVERIFY(fk->getActionType(Constraint::DeleteAction) == ActionType::Cascade);
	QCOMPARE(language->getIndexCount(), 1u);
	QTRY_COMPARE(cards->count(), 1);
	QCOMPARE(reg.entries(false).constFirst().instruction, QString("Preserve translated descriptions."));

	auto *view = dynamic_cast<TableView *>(main->getOverlyingObject());
	QVERIFY(view && view->isVisible());
	const auto bounds = view->sceneBoundingRect();
	QStringList rows;
	for(double y = bounds.top(); y < bounds.bottom(); ++y)
		if(auto *row = view->columnRowAt(QPointF(bounds.center().x(), y)))
			if(auto *object = row->selectableObject(); object && !rows.contains(object->getName()))
				rows.append(object->getName());
	QVERIFY(rows.contains("code") && rows.contains("label") && rows.contains("description"));
	auto *language_view = dynamic_cast<TableView *>(language->getOverlyingObject());
	QVERIFY(language_view && !language_view->isVisible());
	model->getOperationList()->undoOperation();
	reg.refresh(true);
	QVERIFY(!db->getTable(main_name) && !db->getTable(language_name));
	model->getOperationList()->redoOperation();
	reg.refresh(true);
	main = db->getTable(main_name);
	language = db->getTable(language_name);
	QVERIFY(main && language && Mdm::languageExtensionOf(main) == language);
	model->setModified(false);
}

void ModelWidgetTest::rebasesColumnOrderWithoutLosingDraftEdits()
{
	DatabaseModel model;
	model.createSystemObjects(true);
	const auto add_column = [](Table *table, const QString &name) {
		auto *column = new Column;
		column->setName(name);
		column->setType(PgSqlType(name == "ord_" ? "bigint" : "text"));
		table->addColumn(column);
		return column;
	};
	auto *table = new Table;
	table->setName("ordered");
	table->setSchema(model.getSchema("public"));
	auto *pk = new Constraint;
	pk->setName("ord_");
	pk->setConstraintType(ConstraintType::PrimaryKey);
	pk->addColumn(add_column(table, "ord_"), Constraint::SourceCols);
	table->addConstraint(pk);
	auto *start = add_column(table, "label");
	auto *end = add_column(table, "retired");
	add_column(table, "details");
	model.addTable(table);
	auto &reg = model.getChangeRegister();
	reg.enable("model.changes.dbm");
	start->setName("draftLabel");
	table->removeObject(end);
	delete end;
	add_column(table, "local");
	add_column(table, "adopted");
	reg.refresh();
	for(const auto &row : reg.entries(false))
		if(row.kind == "rename-column")
			reg.setInstruction(row.id, "Keep the label values.");

	Table projected;
	projected.setName(table->getName());
	projected.setSchema(table->getSchema());
	auto *projected_pk = new Constraint;
	projected_pk->setName("ord_");
	projected_pk->setConstraintType(ConstraintType::PrimaryKey);
	projected_pk->addColumn(add_column(&projected, "ord_"), Constraint::SourceCols);
	projected.addConstraint(projected_pk);
	for(const auto &name : {"details", "adopted", "upstream", "retired", "label"})
		add_column(&projected, name);
	projected.getColumn("retired")->setType(PgSqlType::parseString("varchar(42)"));

	QStringList actions;
	reg.rebaseColumns(table, &projected, actions);
	reg.refresh(true);
	QStringList columns;
	for(auto *column : *table->getObjectList(ObjectType::Column))
		columns.append(column->getName());
	QCOMPARE(columns, (QStringList{"ord_", "details", "adopted", "upstream", "draftLabel", "local"}));
	QVERIFY(actions.join('\n').contains("Aligned column order"));
	const auto entries = reg.entries(false);
	QCOMPARE(entries.size(), 3);
	QCOMPARE(entries.constFirst().instruction, QString("Keep the label values."));
	for(const auto &row : entries)
		if(row.kind == "delete-column")
			QCOMPARE(reg.revert(row.id), table);
	QCOMPARE(table->getColumn(4u)->getName(), QString("retired"));
	QCOMPARE(table->getColumn(4u)->getType().getLength(), 42u);
	QCOMPARE(reg.entries(false).size(), 2);
}

#include "mdmregisterscenarios.inc"

QTEST_MAIN(ModelWidgetTest)
#include "modelwidgettest.moc"

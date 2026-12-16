/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
namespace
{
Table *registerTable(DatabaseModel &model, const QString &name)
{
	auto *table = new Table;
	table->setName(name);
	table->setSchema(model.getSchema("public"));
	model.addTable(table);
	return table;
}

Column *registerColumn(Table *table, const QString &name, const QString &type)
{
	auto *column = new Column;
	column->setName(name);
	column->setType(PgSqlType::parseString(type));
	table->addColumn(column);
	return column;
}

Index *registerIndex(Table *table, Column *column, const QString &name)
{
	auto *index = new Index;
	index->setName(name);
	index->setIndexingType(IndexingType(IndexingType::Btree));
	index->addIndexElement(column, nullptr, nullptr, false, true, false);
	table->addIndex(index);
	return index;
}

QString registerOperation(const Mdm::ChangeRegister &reg, const QString &kind)
{
	for(const auto &row : reg.entries(false))
		if(row.kind == kind)
			return row.id;
	return {};
}

void addDraftFixtureKey(Table *table, const QString &name)
{
	auto *column = registerColumn(table, name, "integer");
	column->setNotNull(true);
	auto *primary = new Constraint;
	primary->setName(name);
	primary->setConstraintType(ConstraintType::PrimaryKey);
	primary->addColumn(column, Constraint::SourceCols);
	table->addConstraint(primary);
}
}

void ModelWidgetTest::draftTableStatusSurvivesSaveAndRebase() try
{
	using Status = Mdm::MigrationTableStatus;
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("changes.dbm");
	DatabaseModel model;
	model.createSystemObjects(true);
	auto *existing = registerTable(model, "blk_legacy");
	addDraftFixtureKey(existing, "blkleg_");
	auto &reg = model.getChangeRegister();
	reg.enable(filename);
	auto *blocked = registerTable(model, "blocked_m");
	addDraftFixtureKey(blocked, "blk_");
	auto *parent = registerTable(model, "portfolio_m");
	addDraftFixtureKey(parent, "prt_");
	auto *child = registerTable(model, "prt_contract");
	addDraftFixtureKey(child, "prtctr_");
	auto *grandchild = registerTable(model, "prtctr_item");
	addDraftFixtureKey(grandchild, "prtctritm_");
	auto *translation = registerTable(model, "prt_contract_l");
	addDraftFixtureKey(translation, "prtctr_l_");
	auto *unrelated = registerTable(model, "different");
	addDraftFixtureKey(unrelated, "dif_");
	reg.refresh();

	QCOMPARE(reg.tableStatus(parent), Status::New);
	const auto blocked_reason = reg.toggleTableDraft(blocked);
	QVERIFY(blocked_reason.contains("public.blk_legacy"));
	QCOMPARE(reg.tableStatus(blocked), Status::New);
	QVERIFY(reg.toggleTableDraft(parent).isEmpty());
	QCOMPARE(reg.tableStatus(child), Status::InheritedDraft);
	QCOMPARE(reg.tableStatus(grandchild), Status::InheritedDraft);
	QCOMPARE(reg.tableStatus(translation), Status::InheritedDraft);
	QCOMPARE(reg.tableStatus(unrelated), Status::New);
	QVERIFY(reg.toggleTableDraft(child).isEmpty());
	QCOMPARE(reg.tableStatus(child), Status::Draft);
	QVERIFY(reg.toggleTableDraft(child).isEmpty());
	QCOMPARE(reg.tableStatus(child), Status::InheritedDraft);
	QVERIFY(reg.toggleTableDraft(child).isEmpty());
	model.saveModel(filename, SchemaParser::XmlCode);

	QFile file(filename);
	QVERIFY(file.open(QIODevice::ReadOnly));
	const auto source = file.readAll();
	QCOMPARE(source.count(" draft=\"true\""), 2);
	DatabaseModel reopened;
	reopened.createSystemObjects(false);
	reopened.loadModel(filename);
	auto &loaded = reopened.getChangeRegister();
	parent = reopened.getTable("public.portfolio_m");
	child = reopened.getTable("public.prt_contract");
	grandchild = reopened.getTable("public.prtctr_item");
	QVERIFY(parent && child && grandchild);
	QCOMPARE(loaded.tableStatus(parent), Status::Draft);
	QCOMPARE(loaded.tableStatus(child), Status::Draft);
	QCOMPARE(loaded.tableStatus(grandchild), Status::InheritedDraft);

	Table projected;
	projected.setName(parent->getName());
	projected.setSchema(parent->getSchema());
	addDraftFixtureKey(&projected, "prt_");
	QStringList findings;
	loaded.refresh();
	loaded.rebaseColumns(parent, &projected, findings);
	loaded.refresh();
	QCOMPARE(loaded.tableStatus(parent), Status::Existing);
	QCOMPARE(loaded.tableStatus(child), Status::Draft);
	QCOMPARE(loaded.tableStatus(grandchild), Status::InheritedDraft);
	QCOMPARE(loaded.save().count(" draft=\"true\""), 1);
	loaded.clear();
	QCOMPARE(loaded.tableStatus(child), Status::Existing);
	QCOMPARE(loaded.tableStatus(grandchild), Status::Existing);
	QVERIFY(loaded.save().isEmpty());
}
catch(Exception &error)
{
	QFAIL(qPrintable(error.getExceptionsText()));
}

void ModelWidgetTest::draftTableFooterAndRegisterStayInSync()
{
	using Status = Mdm::MigrationTableStatus;
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("changes.dbm");
	DatabaseModel seed;
	seed.createSystemObjects(true);
	seed.getChangeRegister().enable(filename);
	auto *parent = registerTable(seed, "portfolio_m");
	addDraftFixtureKey(parent, "prt_");
	seed.saveModel(filename, SchemaParser::XmlCode);

	MainWindow window;
	window.initMainWindow();
	QTimer modal_guard;
	connect(&modal_guard, &QTimer::timeout, &window, [] {
		if(auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			message->reject();
	});
	modal_guard.start(10);
	window.loadModel(filename);
	window.show();
	auto *model = window.getCurrentModel();
	QVERIFY(model);
	auto *db = model->getDatabaseModel();
	auto *table = db->getTable("public.portfolio_m");
	QVERIFY(table);
	auto *view = dynamic_cast<TableView *>(table->getOverlyingObject());
	QVERIFY(view && view->isVisible());
	auto *register_button = window.findChild<QPushButton *>("change_register_btn");
	QVERIFY(register_button);
	register_button->click();
	auto *cards = window.findChild<QListWidget *>("mdm_register_cards");
	QVERIFY(cards);
	QTRY_COMPARE(cards->count(), 1);
	const auto status_button = [&]() {
		return cards->itemWidget(cards->item(0))->findChild<QToolButton *>("mdm_register_migration_status");
	};
	QVERIFY(status_button());
	QCOMPARE(status_button()->text(), QString("New"));
	status_button()->click();
	QCOMPARE(db->getChangeRegister().tableStatus(table), Status::Draft);
	QTRY_COMPARE(status_button()->text(), QString("Draft"));

	auto *viewport = model->getViewport();
	viewport->centerOn(view->sceneBoundingRect().center());
	QPoint hit(-1, -1);
	const auto bounds = view->sceneBoundingRect();
	for(double y = bounds.bottom(); y >= bounds.top() && hit.x() < 0; --y)
		for(double x = bounds.left(); x < bounds.right(); ++x)
			if(view->migrationStatusControlAt(QPointF(x, y)))
			{
				hit = viewport->mapFromScene(QPointF(x, y));
				break;
			}
	QVERIFY(viewport->viewport()->rect().contains(hit));
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
	QTRY_COMPARE(db->getChangeRegister().tableStatus(table), Status::New);
	QTRY_COMPARE(status_button()->text(), QString("New"));
	model->setModified(false);
}

void ModelWidgetTest::registerTracksExistingAndNewTablesDifferently_data()
{
	QTest::addColumn<bool>("new_table");
	QTest::newRow("baseline table") << false;
	QTest::newRow("new table") << true;
}

void ModelWidgetTest::registerTracksExistingAndNewTablesDifferently()
{
	QFETCH(bool, new_table);
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("changes.dbm");
	DatabaseModel model;
	model.createSystemObjects(true);
	auto &reg = model.getChangeRegister();
	if(new_table)
		reg.enable(filename);
	auto *table = registerTable(model, "invoice");
	auto *memo = registerColumn(table, "memo", "varchar(25)");
	auto *amount = registerColumn(table, "amount", "integer");
	auto *obsolete = registerColumn(table, "obsolete", "text");
	obsolete->setComment("Preserve on restore");
	registerColumn(table, "last_original", "text");
	auto *check = new Constraint;
	check->setName("invoice_amount_c");
	check->setConstraintType(ConstraintType::Check);
	check->setExpression("amount >= 0");
	table->addConstraint(check);
	auto *old_index = registerIndex(table, amount, "invoice_old_i");
	reg.enable(filename);
	reg.refresh();
	table->setName("revisedInvoice");
	memo->setName("note");
	memo->setNotNull(true);
	memo->setType(PgSqlType::parseString("varchar(60)"));
	amount->setType(PgSqlType("bigint"));
	table->removeObject(check);
	table->removeObject(old_index);
	table->removeObject(obsolete);
	delete check;
	delete old_index;
	delete obsolete;
	registerIndex(table, registerColumn(table, "extra", "text"), "invoice_extra_i");
	reg.refresh();
	model.saveModel(filename, SchemaParser::XmlCode);

	DatabaseModel reopened;
	reopened.createSystemObjects(false);
	reopened.loadModel(filename);
	auto &saved = reopened.getChangeRegister();
	saved.refresh();
	auto *live = reopened.getTable("public.\"revisedInvoice\"");
	QVERIFY(live);
	if(new_table)
	{
		QCOMPARE(saved.entries(true).size(), 1);
		QVERIFY(!registerOperation(saved, "add-table").isEmpty());
		QVERIFY(live->getColumn("note") && live->getIndex("invoice_extra_i"));
		reopened.removeTable(live);
		delete live;
		saved.refresh();
		QVERIFY(saved.entries(true).isEmpty());
		return;
	}

	QCOMPARE(saved.entries(false).size(), 10);
	OperationList history(&reopened);
	const auto deleted_column = registerOperation(saved, "delete-column");
	QVERIFY(saved.canRevert(deleted_column));
	QCOMPARE(saved.revert(deleted_column, &history), live);
	QCOMPARE(live->getColumn(2u)->getName(), QString("obsolete"));
	QCOMPARE(live->getColumn(4u)->getName(), QString("extra"));
	history.undoOperation();
	saved.refresh();
	QVERIFY(!live->getColumn("obsolete") && saved.canRevert(deleted_column));
	history.redoOperation();
	saved.refresh();
	QCOMPARE(live->getColumn(2u)->getName(), QString("obsolete"));
	QCOMPARE(live->getColumn(4u)->getName(), QString("extra"));
	QCOMPARE(live->getColumn("obsolete")->getComment(), QString("Preserve on restore"));

	for(const auto &kind : {"delete-constraint", "delete-index", "rename-column", "rename-table",
		"change-not-null", "change-type", "change-type-parameters"})
	{
		const auto operation = registerOperation(saved, kind);
		QVERIFY2(saved.canRevert(operation), kind);
		QCOMPARE(saved.revert(operation), live);
		QVERIFY2(registerOperation(saved, kind).isEmpty(), kind);
	}
	QCOMPARE(live->getSignature(), QString("public.invoice"));
	QVERIFY(live->getColumn("memo"));
	QVERIFY(!live->getColumn("memo")->isNotNull());
	QCOMPARE(live->getColumn("memo")->getType().getLength(), 25u);
	QCOMPARE(*live->getColumn("amount")->getType(), QString("integer"));
	QVERIFY(live->getConstraint("invoice_amount_c"));
	QVERIFY(live->getIndex("invoice_old_i"));
	QVERIFY(!registerOperation(saved, "add-column").isEmpty());
	QVERIFY(!registerOperation(saved, "add-index").isEmpty());
}

void ModelWidgetTest::registerRejectsOccupiedRestoreNamesAfterReload()
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("changes.dbm");
	DatabaseModel model;
	model.createSystemObjects(true);
	auto *original = registerTable(model, "invoice");
	registerColumn(original, "original_value", "text");
	model.getChangeRegister().enable(filename);
	model.removeTable(original);
	delete original;
	registerColumn(registerTable(model, "invoice"), "replacement_value", "text");
	model.saveModel(filename, SchemaParser::XmlCode);

	DatabaseModel reopened;
	reopened.createSystemObjects(false);
	reopened.loadModel(filename);
	auto &reg = reopened.getChangeRegister();
	reg.refresh();
	const auto deletion = registerOperation(reg, "delete-table");
	QVERIFY(!deletion.isEmpty());
	QCOMPARE(reg.entries(false).size(), 2);
	auto *replacement = reopened.getTable("public.invoice");
	QVERIFY(replacement && replacement->getColumn("replacement_value"));
	QVERIFY_THROWS_EXCEPTION(Exception, reg.revert(deletion));
	QCOMPARE(reopened.getTable("public.invoice"), replacement);
	reopened.removeTable(replacement);
	delete replacement;
	reg.refresh();
	auto *restored = reg.revert(deletion);
	QVERIFY(restored && restored->getColumn("original_value"));
	QVERIFY(reg.entries(false).isEmpty());
}

void ModelWidgetTest::registerRepairsLegacyIdentityAndIgnoresAudit()
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("changes.dbm");
	DatabaseModel model;
	model.createSystemObjects(true);
	auto *table = registerTable(model, "invoice");
	auto *identity = registerColumn(table, "inv_", "bigint");
	identity->setIdentityType(IdentityType("BY DEFAULT"));
	auto *audit = registerColumn(table, "created_dati", "timestamp");
	auto &reg = model.getChangeRegister();
	reg.enable(filename);
	table->setName("revisedInvoice");
	audit->setNotNull(true);
	model.saveModel(filename, SchemaParser::XmlCode);
	QCOMPARE(reg.entries(false).size(), 1);

	QFile fixture(filename);
	QVERIFY(fixture.open(QIODevice::ReadOnly));
	auto legacy = fixture.readAll();
	fixture.close();
	const auto match = QRegularExpression(R"(<original name="inv_"[^>]*>)").match(QString::fromUtf8(legacy));
	QVERIFY(match.hasMatch());
	auto old_field = match.captured().toUtf8();
	auto missing_identity = old_field;
	missing_identity.replace(" identity=\"BY DEFAULT\"", "");
	QVERIFY(old_field != missing_identity);
	legacy.replace(old_field, missing_identity);
	QVERIFY(fixture.open(QIODevice::WriteOnly | QIODevice::Truncate));
	QCOMPARE(fixture.write(legacy), legacy.size());
	fixture.close();
	DatabaseModel reopened;
	reopened.createSystemObjects(false);
	reopened.loadModel(filename);
	auto &loaded = reopened.getChangeRegister();
	QCOMPARE(loaded.entries(false).size(), 1);
	QCOMPARE(loaded.entries(false).front().kind, QString("rename-table"));
	auto *live = reopened.getTable("public.\"revisedInvoice\"");
	QVERIFY(live && live->getColumn("inv_")->isIdentity() && live->getColumn("created_dati"));
	live->getColumn("inv_")->setIdentityType(IdentityType("ALWAYS"));
	loaded.refresh();
	QCOMPARE(loaded.entries(false).size(), 2);
	QCOMPARE(loaded.entries(false).last().kind, QString("change-identity"));
	QCOMPARE(loaded.entries(false).last().before, QString("BY DEFAULT"));
}

void ModelWidgetTest::registerRestoresDescriptiveLinkAndUndoRedo_data()
{
	QTest::addColumn<bool>("deleted_target");
	QTest::newRow("target exists") << false;
	QTest::newRow("target must be restored") << true;
}

void ModelWidgetTest::registerRestoresDescriptiveLinkAndUndoRedo()
{
	QFETCH(bool, deleted_target);
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("changes.dbm");
	DatabaseModel seed;
	seed.createSystemObjects(true);
	const auto module = [&](const QString &name, const QString &key, const QString &type) {
		auto *table = registerTable(seed, name);
		auto *field = registerColumn(table, key, type);
		field->setNotNull(true);
		auto *pk = new Constraint;
		pk->setName(key);
		pk->setConstraintType(ConstraintType::PrimaryKey);
		pk->addColumn(field, Constraint::SourceCols);
		table->addConstraint(pk);
		return table;
	};
	const auto relation = [&](Table *source, Column *field, Table *target, const QString &name) {
		auto *fk = new Constraint;
		fk->setName(name);
		fk->setConstraintType(ConstraintType::ForeignKey);
		fk->setReferencedTable(target);
		fk->addColumn(field, Constraint::SourceCols);
		fk->addColumn(target->getPrimaryKey()->getColumn(0, Constraint::SourceCols), Constraint::ReferencedCols);
		source->addConstraint(fk);
		seed.updateTableFKRelationships(source);
		return fk;
	};
	auto *document = module("document", "doc_", "bigint");
	auto *reason = module("doc_reason_e", "docrea_", "smallint");
	auto *user = module("std_user", "stdusr_", "bigint");
	registerColumn(reason, "code", "text")->setNotNull(true);
	registerColumn(reason, "label", "varchar(60)")->setNotNull(true);
	auto *field = registerColumn(document, "docrea_", "smallint");
	auto *fk = relation(document, field, reason, "doc0rea_");
	relation(document, registerColumn(document, "stdusr_created", "bigint"), user, "doc_stdusr_created");
	registerColumn(document, "created_dati", "timestamp with time zone");
	auto &original = seed.getChangeRegister();
	original.enable(filename);
	document->removeObject(fk);
	seed.updateTableFKRelationships(document);
	document->removeObject(field);
	delete fk;
	delete field;
	if(deleted_target)
	{
		seed.removeTable(reason);
		delete reason;
	}
	seed.saveModel(filename, SchemaParser::XmlCode);

	MainWindow window;
	window.initMainWindow();
	QString warn;
	QTimer modal_guard;
	connect(&modal_guard, &QTimer::timeout, &window, [&] {
		if(auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
		{
			warn = message->text();
			message->reject();
		}
		else if(auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
			if(auto *label = dialog->findChild<QLabel *>("msg_lbl"))
			{
				warn = label->text();
				dialog->reject();
			}
	});
	modal_guard.start(10);
	window.loadModel(filename);
	window.show();
	auto *model = window.getCurrentModel();
	QVERIFY(model);
	auto *db = model->getDatabaseModel();
	auto &reg = db->getChangeRegister();
	document = db->getTable("public.document");
	QVERIFY(document && document->getColumn("created_dati"));
	window.findChild<QPushButton *>("change_register_btn")->click();
	auto *cards = window.findChild<QListWidget *>("mdm_register_cards");
	QVERIFY(cards);
	QTRY_COMPARE(cards->count(), deleted_target ? 2 : 1);
	if(deleted_target)
	{
		const auto deletion = registerOperation(reg, "delete-table");
		for(int i = 0; i < cards->count(); ++i)
			if(cards->item(i)->data(Qt::UserRole).toString() == deletion)
			{
				auto *button = cards->itemWidget(cards->item(i))->findChild<QToolButton *>("mdm_register_restore");
				QVERIFY(button);
				button->click();
				break;
			}
		QVERIFY(db->getTable("public.doc_reason_e"));
		QVERIFY(!document->getColumn("docrea_"));
		QVERIFY(!document->getConstraint("doc0rea_"));
		model->getOperationList()->undoOperation();
		QVERIFY(!db->getTable("public.doc_reason_e"));
		model->setModified(true);
		QTRY_COMPARE(cards->count(), 2);
	}
	const auto deletion = registerOperation(reg, "delete-column");
	for(int i = 0; i < cards->count(); ++i)
		if(cards->item(i)->data(Qt::UserRole).toString() == deletion)
		{
			auto *button = cards->itemWidget(cards->item(i))->findChild<QToolButton *>("mdm_register_restore");
			QVERIFY(button);
			button->click();
			break;
		}
	QVERIFY2(warn.isEmpty(), qPrintable(warn));

	const auto check_link = [&] {
		auto *target = db->getTable("public.doc_reason_e");
		QVERIFY(target);
		auto *key = document->getConstraint("doc0rea_");
		QVERIFY(key && Mdm::foreignKeyIndex(document, key));
		auto *link = db->getRelationship(document, target, key);
		QVERIFY(link && Mdm::describeLink(link)->kind == Mdm::Kind::Descriptive);
		model->getScene()->refreshModuleMemberships();
		auto *target_view = dynamic_cast<TableView *>(target->getOverlyingObject());
		QVERIFY(target_view && !model->getScene()->moduleMembershipItem(target_view));
		for(auto *view : model->getScene()->getRelationshipViews())
			QVERIFY(!Mdm::isAuditForeignKey(view->getUnderlyingObject()->getReferenceForeignKey()));
	};
	check_link();
	QVERIFY(reg.entries(false).isEmpty());
	auto *undo = window.findChild<QAction *>("action_undo");
	auto *redo = window.findChild<QAction *>("action_redo");
	QTRY_VERIFY(undo && undo->isEnabled());
	window.activateWindow();
	model->setFocus();
	const auto execute_shortcut = [&](QAction *action, Qt::Key key) {
		QCOMPARE(action->shortcut(), QKeySequence(Qt::CTRL | key));
		QSignalSpy triggered(action, &QAction::triggered);
		if(QGuiApplication::platformName() == "offscreen")
			action->trigger();
		else
		{
			QVERIFY(QTest::qWaitForWindowActive(&window, 1000));
			QTest::keyClick(window.windowHandle(), key, Qt::ControlModifier);
		}
		QTRY_COMPARE_WITH_TIMEOUT(triggered.count(), 1, 1500);
		QVERIFY2(warn.isEmpty(), qPrintable(warn));
	};
	execute_shortcut(undo, Qt::Key_Z);
	QTRY_VERIFY_WITH_TIMEOUT(!document->getColumn("docrea_"), 1500);
	QVERIFY(!document->getConstraint("doc0rea_"));
	QCOMPARE(db->getTable("public.doc_reason_e") != nullptr, !deleted_target);
	QTRY_VERIFY(redo && redo->isEnabled());
	execute_shortcut(redo, Qt::Key_Y);
	QTRY_VERIFY_WITH_TIMEOUT(document->getColumn("docrea_"), 1500);
	check_link();
	QVERIFY2(warn.isEmpty(), qPrintable(warn));
	model->setModified(false);
}

void ModelWidgetTest::rebaseDoesNotMergeReplacementColumnIntoRenamedOriginal()
{
	DatabaseModel model;
	model.createSystemObjects(true);
	auto *table = registerTable(model, "invoice");
	auto *key = registerColumn(table, "inv_", "bigint");
	auto *primary = new Constraint;
	primary->setConstraintType(ConstraintType::PrimaryKey);
	primary->setName("inv_");
	primary->addColumn(key, Constraint::SourceCols);
	table->addConstraint(primary);
	auto *label = registerColumn(table, "label", "varchar(25)");
	registerColumn(table, "untouched", "text");
	auto &reg = model.getChangeRegister();
	reg.enable("changes.dbm");
	label->setName("draftLabel");
	registerColumn(table, "label", "integer");
	reg.refresh();

	Table projected;
	projected.setName("invoice");
	projected.setSchema(table->getSchema());
	auto *projected_key = registerColumn(&projected, "inv_", "bigint");
	auto *projected_primary = new Constraint;
	projected_primary->setConstraintType(ConstraintType::PrimaryKey);
	projected_primary->setName("inv_");
	projected_primary->addColumn(projected_key, Constraint::SourceCols);
	projected.addConstraint(projected_primary);
	registerColumn(&projected, "untouched", "text");
	registerColumn(&projected, "label", "varchar(50)");
	QStringList findings;
	reg.rebaseColumns(table, &projected, findings);
	reg.refresh(true);
	QCOMPARE(table->getColumn(1u)->getName(), QString("untouched"));
	QCOMPARE(table->getColumn(2u)->getName(), QString("draftLabel"));
	QCOMPARE(table->getColumn(2u)->getType().getLength(), 50u);
	QCOMPARE(table->getColumn(3u)->getName(), QString("label"));
	QCOMPARE(*table->getColumn(3u)->getType(), QString("integer"));
	QCOMPARE(reg.entries(false).size(), 2);
	QVERIFY(!registerOperation(reg, "rename-column").isEmpty());
	QVERIFY(!registerOperation(reg, "add-column").isEmpty());
}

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

void ModelWidgetTest::tracksDomainsAndRendersPostgresTypeAliases()
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	DatabaseModel model;
	model.createSystemObjects(true);
	auto *table = registerTable(model, "address");
	addDraftFixtureKey(table, "adr_");
	const auto path = directory.filePath("model.changes.dbm");
	auto &reg = model.getChangeRegister();
	reg.enable(path);
	auto *domain = new Domain;
	domain->setSchema(model.getSchema("public"));
	domain->setName("stPostalCode");
	domain->setType(PgSqlType::parseString("varchar(20)"));
	domain->addCheckConstraint("postalValue", "length(VALUE) > 0");
	model.addDomain(domain);
	reg.refresh();
	QVERIFY(!registerOperation(reg, "add-domain").isEmpty());
	reg.acceptProjectedDeclaration(domain);
	domain->setName("stAddressPostalCode");
	reg.refresh();
	QVERIFY(!registerOperation(reg, "change-domain").isEmpty());

	for(const auto &[declared, expected] : std::vector<std::pair<QString, QString>>{
		{"character varying(120)", "varchar(120)"},
		{"timestamp(3) with time zone", "timestamptz(3)"},
		{"timestamp(2) without time zone", "timestamp(2)"}})
	{
		auto *column = registerColumn(table, "example", declared);
		TableObjectView row(column);
		row.configureObject();
		auto *label = static_cast<QGraphicsSimpleTextItem *>(row.getChildObject(TableObjectView::TypeLabel));
		QCOMPARE(label->text().trimmed(), expected);
		table->removeObject(column);
		delete column;
	}
	model.saveModel(path, SchemaParser::XmlCode);
	DatabaseModel reopened;
	reopened.createSystemObjects(false);
	reopened.loadModel(path);
	QVERIFY(reopened.getDomain("public.\"stAddressPostalCode\""));
	QVERIFY(!registerOperation(reopened.getChangeRegister(), "change-domain").isEmpty());
}

void ModelWidgetTest::synchronizesTranslatedCheckNamesAndReportsUnexpectedConstraints()
{
	DatabaseModel model;
	model.createSystemObjects(true);
	auto *main = registerTable(model, "catalog_d");
	addDraftFixtureKey(main, "cat_");
	registerColumn(main, "name", "varchar(120)")->setNotNull(true);
	auto *translation = registerTable(model, "catalog_l");
	addDraftFixtureKey(translation, "cat_l_");
	translation->getColumn("cat_l_")->setType(PgSqlType("bigint"));
	registerColumn(translation, "cat__", "integer")->setNotNull(true);
	registerColumn(translation, "languageCode", "varchar(35)")->setNotNull(true);
	auto *translated = registerColumn(translation, "name", "varchar(120)");
	auto *source = new Constraint;
	source->setName("minLength_sc");
	source->setConstraintType(ConstraintType::Check);
	source->setExpression("length(public.catalog_d.name) > 1");
	main->addConstraint(source);
	auto *unexpected = new Constraint;
	unexpected->setName("extra_u");
	unexpected->setConstraintType(ConstraintType::Unique);
	unexpected->addColumn(translated, Constraint::SourceCols);
	translation->addConstraint(unexpected);
	const auto repaired = Mdm::verify(&model);
	QVERIFY(!repaired.repairs.isEmpty());
	QCOMPARE(source->getName(), QString("name_minLength_c"));
	auto *copy = translation->getConstraint(source->getName());
	QVERIFY(copy);
	QCOMPARE(copy->getExpression(), QString("name IS NULL OR (length(name) > 1)"));
	QVERIFY(translation->getConstraint("name_nonBlank_ac"));
	QVERIFY(repaired.problems.join('\n').contains("extra_u"));
	QVERIFY(translation->getConstraint("extra_u"));
	QVERIFY(Mdm::verify(&model).repairs.isEmpty());
	main->removeObject(source);
	const auto removed = Mdm::verify(&model);
	QVERIFY(!translation->getConstraint("name_minLength_c"));
	QVERIFY(removed.repairs.join('\n').contains("name_minLength_c"));
	delete source;
}

void ModelWidgetTest::platformDraftConstraintControls()
{
	const auto source = qEnvironmentVariable("MDM_TEST_PLATFORM_DRAFT");
	if(source.isEmpty())
		QSKIP("Set MDM_TEST_PLATFORM_DRAFT to exercise Platform's std.changes.dbm on a temporary copy.");
	const auto original_hash = [&] {
		QFile file(source);
		return file.open(QIODevice::ReadOnly) ? QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256) : QByteArray{};
	};
	const auto hash = original_hash();
	QVERIFY(!hash.isEmpty());
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto copy = directory.filePath("model.changes.dbm");
	QVERIFY(QFile::copy(source, copy));
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	model->createSystemObjects(false);
	widget.loadModel(copy);
	auto *table = model->getTable("public.\"stdusrseshis_closeReason_e\"");
	QVERIFY(table);
	auto *view = dynamic_cast<TableView *>(table->getOverlyingObject());
	QVERIFY(view);
	auto *scene = qobject_cast<ObjectsScene *>(view->scene());
	QVERIFY(scene);
	widget.setActiveScene(widget.getScenes().indexOf(scene));
	widget.resize(1100, 780);
	widget.show();
	auto *viewport = widget.getViewport();
	viewport->centerOn(view);
	QCoreApplication::processEvents();
	auto *column = table->getColumn("description");
	auto *second = table->getColumn("label");
	QVERIFY(column && second);
	const auto rowFor = [&](Column *field) -> TableObjectView * {
		for(auto *item : scene->items())
			if(auto *row = dynamic_cast<TableObjectView *>(item); row && row->isVisible() && row->getUnderlyingObject() == field)
				return row;
		return nullptr;
	};
	const auto rowPoint = [&](Column *field) {
		return viewport->mapFromScene(rowFor(field)->sceneBoundingRect().center());
	};
	QVERIFY(rowFor(column) && rowFor(second));
	const auto expected = QStringLiteral("description_nonBlank_ac");
	const auto constraints = Mdm::diagramConstraints(table);
	QVERIFY(std::any_of(constraints.begin(), constraints.end(), [&](const auto &entry) {
		return entry.name == expected && entry.constraint->getName() == expected && entry.kind == "AC";
	}));
	QVERIFY(!table->getConstraint("stdusrseshiscre_description_nonBlank_ac"));
	QTest::mouseMove(viewport->viewport(), rowPoint(column));
	QVERIFY(scene->selectedItems().isEmpty() && !rowFor(column)->hasFakeSelection());
	for(auto *field : {column, second, second})
		QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::ControlModifier, rowPoint(field));
	QCOMPARE(scene->selectedItems().size(), 1);
	QVERIFY(rowFor(column)->hasFakeSelection() && !rowFor(second)->hasFakeSelection());

	QTimer poll;
	bool standard_verified = false, unnamed_verified = false;
	QObject::connect(&poll, &QTimer::timeout, &widget, [&] {
		if(auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget()))
		{
			for(auto *entry : popup->actions())
				if(entry->menu())
					for(auto *action : entry->menu()->actions())
						if(action->objectName() == "mdm_new_check")
						{
							popup->close();
							QTimer::singleShot(0, action, &QAction::trigger);
							return;
						}
			popup->close();
		}
		if(auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		   form && form->objectName() == "mdm_constraint_form")
		{
			const auto close = qScopeGuard([&] { form->reject(); });
			auto *name = form->findChild<QLineEdit *>("mdm_constraint_name");
			auto *preview = form->findChild<QLabel *>("mdm_constraint_name_preview");
			auto *preset = form->findChild<QComboBox *>("mdm_constraint_preset");
			auto *ok = form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
			unnamed_verified = name->isEnabled() && name->text().isEmpty() &&
				preview->text() == "description__c" && ok->isEnabled();
			preset->setCurrentIndex(preset->findText("Email address"));
			standard_verified = !name->isEnabled() && name->text() == "email" &&
				preview->text() == "description_email_sc" && ok->isEnabled();
		}
	});
	poll.start(12);
	QTest::mouseClick(viewport->viewport(), Qt::RightButton, Qt::NoModifier, rowPoint(column));
	QTRY_VERIFY_WITH_TIMEOUT(standard_verified && unnamed_verified, 4000);
	poll.stop();

	scene->clearSelection();
	const auto check_types = [](QComboBox *types) {
		QVERIFY(types);
		for(const auto *type : {"public.st_name", "public.st_dateminute", "public.st_amount", "uuid", "inet"})
			QVERIFY2(types->findText(type) >= 0, type);
		QCOMPARE(types->findText("money"), -1);
	};
	QTimer::singleShot(0, &widget, [&] {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		QVERIFY(form && form->objectName() == "mdm_column_form");
		const auto close = qScopeGuard([&] { if(form->isVisible()) form->reject(); });
		auto *types = form->findChild<QComboBox *>("mdm_column_type");
		check_types(types);
		types->setCurrentText("public.st_amount");
		form->findChild<QLineEdit *>("mdm_column_name")->setText("fixtureColumn");
		form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
	});
	widget.showObjectForm(ObjectType::Column, nullptr, table);
	auto *added = table->getColumn("fixtureColumn");
	auto *amount_domain = model->getDomain("public.st_amount");
	QVERIFY(amount_domain && amount_domain->getType().isExactTo(PgSqlType::parseString("numeric(19,2)")));
	QVERIFY(added && added->getType().getObject() == amount_domain);
	auto *type_row = rowFor(added);
	QVERIFY(type_row);
	const auto *editable_type = type_row->getChildObject(TableObjectView::TypeLabel);
	const auto type_pos = type_row->mapToScene(editable_type->boundingRect().translated(editable_type->pos()).center());
	QTimer::singleShot(0, &widget, [&] {
		auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		QVERIFY(form && form->objectName() == "mdm_edit_column_form");
		const auto close = qScopeGuard([&] { if(form->isVisible()) form->reject(); });
		auto *types = form->findChild<QComboBox *>("mdm_edit_column_type");
		check_types(types);
		QCOMPARE(types->currentText(), QString("public.st_amount"));
		types->setCurrentText("inet");
		form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
	});
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, viewport->mapFromScene(type_pos));
	QVERIFY(added->getType().isExactTo(PgSqlType("inet")));
	model->getChangeRegister().refresh();
	table->setModified(true);
	auto *row = rowFor(added);
	QVERIFY(row);
	const auto *type = row->getChildObject(TableObjectView::TypeLabel);
	const auto right = row->mapToScene(type->boundingRect().translated(type->pos()).center()).y();
	const auto end = row->mapToScene(type->boundingRect().translated(type->pos()).topRight()).x();
	QPoint badge;
	for(int offset = 1; offset <= 28 && badge.isNull(); ++offset)
	{
		const auto pixel = viewport->mapFromScene(QPointF(end + offset, right));
		if(row->migrationStatusAt(viewport->mapToScene(pixel - QPoint(2, 0))) &&
		   row->migrationStatusAt(viewport->mapToScene(pixel + QPoint(2, 0))))
			badge = pixel;
	}
	QVERIFY(!badge.isNull());
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, badge);
	QVERIFY(model->getChangeRegister().columnDrafts(table).value(added->getObjectId()));
	QVERIFY(!view->isSelected() && scene->selectedItems().isEmpty());
	const auto *optionality = rowFor(added)->getChildObject(TableObjectView::ObjDescriptor);
	const auto optionality_pos = rowFor(added)->mapToScene(optionality->boundingRect().translated(optionality->pos()).center());
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, viewport->mapFromScene(optionality_pos));
	QVERIFY(added->isNotNull() && !view->isSelected() && scene->selectedItems().isEmpty());
	for(const auto &spec : Mdm::standardDomains())
	{
		auto *domain = model->getDomain("public." + BaseObject::formatName(spec.name));
		QVERIFY2(domain && domain->isSQLDisabled(), qPrintable(spec.name));
	}
	auto *history = model->getTable("public.stdusrpas_history");
	QVERIFY(history);
	QCOMPARE(history->getColumn(0u)->getName(), QString("stdusrpashis_"));
	QCOMPARE(history->getColumn(1u)->getName(), QString("stdusr__"));
	widget.saveModel(copy);
	DatabaseModel saved;
	saved.createSystemObjects(false);
	saved.loadModel(copy);
	QCOMPARE(saved.getTable("public.stdusrpas_history")->getColumn(0u)->getName(), QString("stdusrpashis_"));
	QCOMPARE(original_hash(), hash);
}

void ModelWidgetTest::draftTableStatusSurvivesSaveAndRebase() try
{
	using Status = Mdm::MigrationTableStatus;
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("model.changes.dbm");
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
	const auto filename = directory.filePath("model.changes.dbm");
	DatabaseModel seed;
	seed.createSystemObjects(true);
	seed.getChangeRegister().enable(filename);
	auto *parent = registerTable(seed, "portfolio");
	addDraftFixtureKey(parent, "prt_");
	registerColumn(parent, "details", "text");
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
	auto *table = db->getTable("public.portfolio");
	QVERIFY(table);
	auto *view = dynamic_cast<TableView *>(table->getOverlyingObject());
	QVERIFY(view && view->isVisible());
	auto *register_button = window.findChild<QPushButton *>("change_register_btn");
	QVERIFY(register_button);
	register_button->click();
	auto *cards = window.findChild<QListWidget *>("mdm_register_cards");
	QVERIFY(cards);
	QTRY_COMPARE(cards->count(), 2);
	const auto status_button = [&]() {
		return cards->itemWidget(cards->item(0))->findChild<QToolButton *>("mdm_register_migration_status");
	};
	QVERIFY(status_button());
	QCOMPARE(status_button()->text(), QString("New table"));
	status_button()->click();
	QCOMPARE(db->getChangeRegister().tableStatus(table), Status::Draft);
	QTRY_COMPARE(status_button()->text(), QString("Draft table"));

	auto *viewport = model->getViewport();
	viewport->centerOn(view->sceneBoundingRect().center());
	const auto bounds = view->sceneBoundingRect();
	QRectF status_bounds;
	for(double y = bounds.bottom(); y >= bounds.top(); --y)
		for(double x = bounds.left(); x < bounds.right(); ++x)
			if(view->migrationStatusControlAt(QPointF(x, y)))
				status_bounds = status_bounds.united(QRectF(x, y, 1, 1));
	QVERIFY(!status_bounds.isEmpty());
	const auto hit = viewport->mapFromScene(status_bounds.center());
	QVERIFY(viewport->viewport()->rect().contains(hit));
	QPointF translation;
	for(double x = bounds.right(); x > bounds.left(); --x)
		if(view->translationControlAt({x, status_bounds.center().y()}))
		{
			translation = {x, status_bounds.center().y()};
			break;
		}
	QVERIFY(!translation.isNull());
	QVERIFY(viewport->mapToScene(hit).x() < translation.x());
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
	QTRY_COMPARE(db->getChangeRegister().tableStatus(table), Status::New);
	QTRY_COMPARE(status_button()->text(), QString("New table"));

	auto *column = table->getColumn("details");
	QVERIFY(column);
	const auto column_status_button = [&]() {
		return cards->itemWidget(cards->item(1))->findChild<QToolButton *>("mdm_register_column_migration_status");
	};
	QTRY_VERIFY(column_status_button());
	QCOMPARE(column_status_button()->text(), QString("New column"));
	column_status_button()->click();
	QTRY_COMPARE(column_status_button()->text(), QString("Draft column"));
	QVERIFY(db->getChangeRegister().columnDrafts(table).value(column->getObjectId()));
	QPoint marker(-1, -1);
	for(auto *item : model->getScene()->items())
		if(auto *row = dynamic_cast<TableObjectView *>(item); row && row->getUnderlyingObject() == column)
		{
			const auto rectangle = row->sceneBoundingRect();
			for(double x = rectangle.left(); x < rectangle.right(); ++x)
				if(row->migrationStatusAt({x, rectangle.center().y()}))
				{
					marker = viewport->mapFromScene(QPointF(x + 2, rectangle.center().y()));
					break;
				}
			QVERIFY(viewport->mapToScene(marker).x() > row->mapToScene(row->getChildObject(TableObjectView::NameLabel)->pos()).x());
			break;
		}
	QVERIFY(viewport->viewport()->rect().contains(marker));
	for(int i = 0; i < 24; ++i)
		db->getChangeRegister().addInstruction(QString("Instruction %1").arg(i));
	model->setModified(true);
	QTRY_COMPARE(cards->count(), 26);
	cards->setCurrentRow(0);
	cards->verticalScrollBar()->setValue(cards->verticalScrollBar()->maximum());
	const auto scroll = cards->verticalScrollBar()->value();
	QVERIFY(scroll > 0);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, marker);
	QTRY_COMPARE(column_status_button()->text(), QString("New column"));
	QVERIFY(!db->getChangeRegister().columnDrafts(table).value(column->getObjectId()));
	QCOMPARE(cards->verticalScrollBar()->value(), scroll);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
	QTRY_COMPARE(status_button()->text(), QString("Draft table"));
	QCOMPARE(cards->verticalScrollBar()->value(), scroll);
	model->setModified(false);
}

void ModelWidgetTest::draftColumnStatusSurvivesSaveAndRebase() try
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("model.changes.dbm");
	DatabaseModel model;
	model.createSystemObjects(true);
	auto *existing = registerTable(model, "portfolio");
	addDraftFixtureKey(existing, "prt_");
	auto &reg = model.getChangeRegister();
	reg.enable(filename);
	auto *created = registerTable(model, "prt_contract");
	addDraftFixtureKey(created, "prtctr_");
	auto *deferred = registerColumn(created, "details", "text");
	auto *pending = registerColumn(existing, "pending", "text");
	registerColumn(existing, "createdDati", "timestamptz");
	QVERIFY(!reg.toggleColumnDraft(created->getPrimaryKey()->getColumn(0, Constraint::SourceCols)).isEmpty());
	QVERIFY(!reg.toggleColumnDraft(existing->getColumn("createdDati")).isEmpty());
	QVERIFY(reg.toggleColumnDraft(deferred).isEmpty());
	QVERIFY(reg.toggleColumnDraft(pending).isEmpty());
	deferred->setName("notes");
	reg.refresh();
	for(const auto &entry : reg.entries(false))
		if(entry.kind == "add-column" && entry.object == "notes")
			reg.setInstruction(entry.id, "Preserve the draft instruction.");
	model.saveModel(filename, SchemaParser::XmlCode);
	DatabaseModel reopened;
	reopened.createSystemObjects(false);
	reopened.loadModel(filename);
	auto &loaded = reopened.getChangeRegister();
	loaded.refresh();
	existing = reopened.getTable("public.portfolio");
	created = reopened.getTable("public.prt_contract");
	QVERIFY(existing && created);
	QCOMPARE(loaded.save().count(" draft=\"true\""), 2);
	QVERIFY(loaded.columnDrafts(created).value(created->getColumn("notes")->getObjectId()));
	QVERIFY(loaded.columnDrafts(existing).value(existing->getColumn("pending")->getObjectId()));
	QVERIFY(loaded.entries(false).size() == 3);
	for(const auto &entry : loaded.entries(false))
		if(entry.kind == "add-column" && entry.object == "notes")
			QCOMPARE(entry.instruction, QString("Preserve the draft instruction."));

	Table projected;
	projected.setName(created->getName());
	projected.setSchema(created->getSchema());
	addDraftFixtureKey(&projected, "prtctr_");
	registerColumn(&projected, "notes", "text");
	QStringList findings;
	loaded.rebaseColumns(created, &projected, findings);
	loaded.refresh();
	QVERIFY(loaded.columnDrafts(created).isEmpty());
	QVERIFY(loaded.columnDrafts(existing).value(existing->getColumn("pending")->getObjectId()));
	loaded.clear();
	QVERIFY(loaded.columnDrafts(existing).isEmpty());
}
catch(Exception &error)
{
	QFAIL(qPrintable(error.getExceptionsText()));
}

void ModelWidgetTest::convertsMdmRelationshipTypeWithoutMovingModule()
{
	using Kind = Mdm::Kind;
	ModelWidget widget;
	auto *model = widget.getDatabaseModel();
	auto *operations = widget.getOperationList();
	model->createSystemObjects(true);
	const auto module = [&](const QString &name, const QString &key, const QPointF &position) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model->getSchema("public"));
		table->setPosition(position);
		addDraftFixtureKey(table, key);
		model->addTable(table);
		return table;
	};
	auto *parent = module("portfolio", "prt_", {20, 20});
	auto *child = module("prt_contract", "prtctr_", {290, 180});
	QVERIFY(Mdm::describe(parent));
	QVERIFY(Mdm::describe(child));
	widget.resize(880, 640);
	widget.show();
	QCoreApplication::processEvents();
	auto *scene = widget.getScene();
	QVERIFY(scene);
	scene->refreshModuleMemberships();
	QCOMPARE(Mdm::describe(child)->path, QString("prt"));
	auto *child_view = static_cast<TableView *>(child->getOverlyingObject());
	QVERIFY(scene->moduleMembershipItem(child_view));

	QTimer modal;
	connect(&modal, &QTimer::timeout, &widget, [] {
		if(auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
		{
			auto *role = form->findChild<QLineEdit *>("mdm_relationship_role");
			auto *buttons = form->findChild<QDialogButtonBox *>();
			if(!role || !buttons)
			{
				form->reject();
				return;
			}
			role->setText("approved");
			if(auto *accept = buttons->button(QDialogButtonBox::Ok))
				accept->click();
			if(form->result() != QDialog::Accepted)
				form->reject();
		}
	});
	modal.start(10);
	QVERIFY(Mdm::connectModules(&widget, model, operations, Kind::Ownership, parent, child, nullptr,
								Mdm::MembershipEnds{parent, child}));
	auto *column = child->getColumn("prt__approved");
	QVERIFY(column);
	std::vector<Constraint *> keys;
	child->getForeignKeys(keys, true);
	QCOMPARE(keys.size(), size_t(1));
	auto *fk = keys.front();
	auto *rel = model->getRelationship(child, parent, fk);
	QVERIFY(rel);
	QCOMPARE(Mdm::describeLink(rel)->kind, Kind::Ownership);
	const bool mandatory = column->isNotNull();
	QVERIFY(Mdm::convertModuleRelationship(&widget, model, operations, rel, Kind::Reference));
	scene->refreshModuleMemberships();
	QVERIFY(scene->moduleMembershipItem(child_view));
	QCOMPARE(child->getColumn("prt_approved"), column);
	QCOMPARE(column->isNotNull(), mandatory);
	QCOMPARE(fk->getActionType(Constraint::DeleteAction).getTypeId(), ActionType::NoAction);
	rel = model->getRelationship(child, parent, fk);
	QVERIFY(rel);
	QCOMPARE(Mdm::describeLink(rel)->role, QString("approved"));
	QVERIFY(Mdm::convertModuleRelationship(&widget, model, operations, rel, Kind::Ownership));
	QCOMPARE(child->getColumn("prt__approved"), column);
	QCOMPARE(fk->getActionType(Constraint::DeleteAction).getTypeId(), ActionType::Cascade);
	rel = model->getRelationship(child, parent, fk);
	QVERIFY(rel);
	QVERIFY(Mdm::convertModuleRelationship(&widget, model, operations, rel, Kind::Membership));
	scene->refreshModuleMemberships();
	QVERIFY(scene->moduleMembershipItem(child_view));
	QVERIFY(!child->getColumn("prt__approved"));
	QCOMPARE(Mdm::describe(child)->path, QString("prt"));
	QVERIFY(!model->getRelationship(child, parent, fk));
	operations->undoOperation();
	QCOMPARE(child->getColumn("prt__approved"), column);
	QVERIFY(model->getRelationship(child, parent, fk));
	QCOMPARE(Mdm::describe(child)->path, QString("prt"));

	modal.stop();
	auto *viewport = widget.getViewport();
	viewport->centerOn(child_view->sceneBoundingRect().center());
	const auto area = child_view->sceneBoundingRect();
	QPoint name(-1, -1);
	for(double y = area.top(); y < area.bottom() && name.x() < 0; ++y)
		for(double x = area.center().x(); x > area.left() + 8; --x)
			if(child_view->moduleNameAt({x, y + 3}))
			{
				name = viewport->mapFromScene(QPointF(x, y + 3));
				break;
			}
	QVERIFY(viewport->viewport()->rect().contains(name));
	QTimer choose_kind;
	connect(&choose_kind, &QTimer::timeout, &widget, [] {
		if(auto *form = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
		{
			auto *type = form->findChild<QComboBox *>("mdm_identity_kind");
			auto *buttons = form->findChild<QDialogButtonBox *>();
			if(type && buttons)
			{
				type->setCurrentIndex(type->findData(static_cast<int>(Mdm::TableKind::Register)));
				buttons->button(QDialogButtonBox::Ok)->click();
			}
			if(form->result() != QDialog::Accepted)
				form->reject();
		}
	});
	choose_kind.start(10);
	QTest::mouseClick(viewport->viewport(), Qt::LeftButton, Qt::NoModifier, name);
	QTRY_COMPARE(child->getName(), QString("prt_contract_r"));
	QCOMPARE(Mdm::describe(child)->path, QString("prt"));
	QCOMPARE(Mdm::describe(child)->mnemonic, QString("ctr"));
	QVERIFY(child->getColumn("prt__approved"));
	operations->undoOperation();
	QCOMPARE(child->getName(), QString("prt_contract"));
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
	const auto filename = directory.filePath("model.changes.dbm");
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
		QCOMPARE(saved.entries(true).size(), 5);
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
	const auto filename = directory.filePath("model.changes.dbm");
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
	QCOMPARE(reg.entries(false).size(), 3);
	QVERIFY(!registerOperation(reg, "add-column").isEmpty());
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
	const auto filename = directory.filePath("model.changes.dbm");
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
	const auto filename = directory.filePath("model.changes.dbm");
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
	reg.enable("model.changes.dbm");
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

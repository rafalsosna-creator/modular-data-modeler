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
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <algorithm>
#include "mdm.h"
#include "mdmchangeregister.h"
#include "modelwidget.h"
#include "pgmodelerunittest.h"

// Runs the fix storing the fixed file path in var, skipping the test when the executable can't run
#define FIX_MODEL(var, input, out_name) \
	QString var; \
	if(!fixModel(input, out_name, var)) \
		QSKIP("pgmodeler-cli refused to run due to the license validation")

/*! \brief Exercises the model fix operation (--fix-model) of the pgmodeler-cli executable by running it
as an external process over small model files and inspecting the fixed files it writes */
class CliTest: public QObject, public PgModelerUnitTest {
	Q_OBJECT

	private:
		QTemporaryDir tmp_dir;

		/*! \brief Runs the fix operation over the input file saving the result in the temporary
		directory. On success the path of the fixed file is stored in output. Returns false when the
		executable can't run due to the license validation (the test must then be skipped) */
		bool fixModel(const QString &input, const QString &out_name, QString &output);

		//! \brief Attributes of the <dbmodel> tag of a model file
		static QMap<QString, QString> headerAttributes(const QString &filename);

		//! \brief Rectangles of the <scenes> element of a model file, as the text of each <scene> tag
		static QStringList sceneRects(const QString &filename);

		//! \brief Scene index (the scene attribute) of each table, view, foreign table and textbox, by object name
		static QMap<QString, QString> objectScenes(const QString &filename);

		/*! \brief Names of the objects declared at the root of a model file (excluding relationships, which
		can be generated), as "<tag>:<name>" */
		static QStringList objectNames(const QString &filename);

		static QString fixtureFile(const QString &name);

	public:
		CliTest() : PgModelerUnitTest(SCHEMASDIR){}

	private slots:
		void editsOpenMdmDiagram();
		void fixedModelKeepsSchemaSegmentation();
		void fixedModelKeepsThresholdSegmentation();
		void fixedModelKeepsOtherHeaderAttributes();
		void fixedModelKeepsTheHideRelationshipsOption();
		void fixingModelWithoutSegmentationKeepsItUnsegmented();
		void objectsAfterIdCommentsAreNotDiscarded();
};


void CliTest::editsOpenMdmDiagram() try
{
	const auto path = tmp_dir.filePath("model.changes.dbm");
	ModelWidget seed;
	auto *model = seed.getDatabaseModel();
	model->createSystemObjects(true);
	auto *table = new Table;
	table->setName("invoice");
	table->setSchema(model->getObject("public", ObjectType::Schema));
	auto *id = new Column;
	id->setName("inv_");
	id->setType(PgSqlType("bigint"));
	id->setNotNull(true);
	table->addColumn(id);
	auto *pk = new Constraint;
	pk->setName("inv_");
	pk->setConstraintType(ConstraintType::PrimaryKey);
	pk->addColumn(id, Constraint::SourceCols);
	table->addConstraint(pk);
	model->addTable(table);

	auto *label = new Column;
	label->setName("label");
	label->setType(PgSqlType::parseString("varchar(42)"));
	table->addColumn(label);
	auto *memo = new Column;
	memo->setName("memo");
	memo->setType(PgSqlType("text"));
	table->addColumn(memo);
	auto *language = new Table;
	language->setName("invoice_l");
	language->setSchema(table->getSchema());
	const auto add_column = [language](const QString &name, const QString &type) {
		auto *field = new Column;
		field->setName(name);
		field->setType(PgSqlType::parseString(type));
		language->addColumn(field);
		return field;
	};
	auto *language_id = add_column("inv_l_", "bigint");
	auto *owner_id = add_column("inv__", "bigint");
	add_column("languageCode", "varchar(35)");
	add_column("label", "varchar(42)");
	auto *language_key = new Constraint;
	language_key->setName("inv_l_");
	language_key->setConstraintType(ConstraintType::PrimaryKey);
	language_key->addColumn(language_id, Constraint::SourceCols);
	language->addConstraint(language_key);
	auto *owner_key = new Constraint;
	owner_key->setName("inv_l_inv__");
	owner_key->setConstraintType(ConstraintType::ForeignKey);
	owner_key->setReferencedTable(table);
	owner_key->addColumn(owner_id, Constraint::SourceCols);
	owner_key->addColumn(id, Constraint::ReferencedCols);
	language->addConstraint(owner_key);
	model->addTable(language);
	model->updateTableFKRelationships(language);

	auto *dictionary = new Table;
	dictionary->setName("colour_d");
	dictionary->setSchema(model->getSchema("public"));
	auto *dictionary_id = new Column;
	dictionary_id->setName("col_");
	dictionary_id->setType(PgSqlType("integer"));
	dictionary_id->setNotNull(true);
	dictionary->addColumn(dictionary_id);
	auto *dictionary_pk = new Constraint;
	dictionary_pk->setName("col_");
	dictionary_pk->setConstraintType(ConstraintType::PrimaryKey);
	dictionary_pk->addColumn(dictionary_id, Constraint::SourceCols);
	dictionary->addConstraint(dictionary_pk);
	model->addTable(dictionary);
	auto *partner = new Table;
	partner->setName("partner");
	partner->setSchema(table->getSchema());
	auto *partner_id = new Column;
	partner_id->setName("par_");
	partner_id->setType(PgSqlType("bigint"));
	partner->addColumn(partner_id);
	auto *partner_pk = new Constraint;
	partner_pk->setName("par_");
	partner_pk->setConstraintType(ConstraintType::PrimaryKey);
	partner_pk->addColumn(partner_id, Constraint::SourceCols);
	partner->addConstraint(partner_pk);
	model->addTable(partner);
	seed.saveModel(path);

	QFile original(path);
	QVERIFY(original.open(QIODevice::ReadOnly));
	const auto saved_before = original.readAll();
	original.close();

	const auto conf = tmp_dir.filePath("live-cli-conf");
	const auto work = tmp_dir.filePath("live-cli-tmp");
	QVERIFY(QDir().mkpath(conf));
	QVERIFY(QDir().mkpath(work));
	const QDir templates(GlobalAttributes::getTmplConfigurationPath());
	QDirIterator files(templates.path(), QDir::Files, QDirIterator::Subdirectories);
	while(files.hasNext())
	{
		const auto source = files.next();
		const auto target = QDir(conf).filePath(templates.relativeFilePath(source));
		QVERIFY(QDir().mkpath(QFileInfo(target).absolutePath()));
		QVERIFY(QFile::copy(source, target));
	}
	// The integration profile must not start a network check that can open a modal dialog.
	QFile settings(QDir(conf).filePath("general.conf"));
	QVERIFY(settings.open(QIODevice::ReadWrite));
	auto config = settings.readAll();
	config.replace("check-update=\"true\"", "check-update=\"false\"");
	QVERIFY(settings.resize(0));
	QVERIFY(settings.seek(0));
	QCOMPARE(settings.write(config), config.size());
	settings.close();

	auto env = QProcessEnvironment::systemEnvironment();
#if defined(Q_OS_WIN)
	const QString library_path = "PATH";
#elif defined(Q_OS_MACOS)
	const QString library_path = "DYLD_LIBRARY_PATH";
#else
	const QString library_path = "LD_LIBRARY_PATH";
#endif
	env.insert(library_path, QString(CLI_LIBS_PATH) + QDir::listSeparator() + env.value(library_path));
	env.insert("QT_QPA_PLATFORM", "offscreen");
	env.insert(GlobalAttributes::EnvConfPath, conf);
	env.insert(GlobalAttributes::EnvTmpPath, work);

	QProcess editor, duplicate;
	const auto stop = [](QProcess &process) {
		if(process.state() == QProcess::NotRunning)
			return;
		process.kill();
		process.waitForFinished(5000);
	};
	const auto stop_editors = qScopeGuard([&]() { stop(duplicate); stop(editor); });
	editor.setProcessEnvironment(env);
	editor.start(CLI_GUI_BIN, {path});
	QVERIFY2(editor.waitForStarted(5000), qPrintable(editor.errorString()));

	struct Reply
	{
		int exit_code;
		QJsonObject json;
		QByteArray output;
	};
	const auto invoke = [&](const QStringList &arguments) -> Reply {
		QProcess cli;
		cli.setProcessEnvironment(env);
		cli.start(CLI_BIN, QStringList{"--mdm"} + arguments);
		const auto command = arguments.value(0);
		const bool long_operation = command == "diagram.open" || command == "diagram.new" ||
									command == "diagram.verify" || command == "diagram.repair";
		const int timeout = long_operation ? 65000 : 10000;
		if(!cli.waitForFinished(timeout))
		{
			const auto error = cli.errorString().toUtf8();
			stop(cli);
			return {-1, {}, error};
		}
		const auto out = cli.readAllStandardOutput();
		return {cli.exitCode(), QJsonDocument::fromJson(out).object(), out + cli.readAllStandardError()};
	};
	const auto waitForDiagrams = [&](qsizetype count) {
		QElapsedTimer timer;
		timer.start();
		while(timer.elapsed() < 15000)
		{
			const auto reply = invoke({"diagram.list"});
			if(reply.exit_code == 0 && reply.json.value("data").toObject().value("diagrams").toArray().size() == count)
				return true;
			if(editor.state() == QProcess::NotRunning)
				return false;
			QTest::qWait(50);
		}
		return false;
	};

	QVERIFY2(waitForDiagrams(1), editor.readAllStandardError().constData());
	const QStringList edit {"column.add", "--diagram", path, "--table", "public.invoice", "--column", "itemCode",
		"--type", "varchar(42)", "--mandatory", "true", "--description", "Item code"};
	auto oversized = edit;
	oversized[oversized.indexOf("--type") + 1] = "varchar(10485761)";
	const auto invalid_type = invoke(oversized + QStringList{"--preview"});
	QCOMPARE(invalid_type.exit_code, 7);

	const auto preview = invoke(edit + QStringList{"--preview"});
	QVERIFY2(preview.exit_code == 0, preview.output.constData());
	QCOMPARE(preview.json.value("mode").toString(), QString("preview"));
	const auto proposed_register = preview.json.value("changes").toArray();
	QVERIFY(std::any_of(proposed_register.begin(), proposed_register.end(), [](const auto &value) {
		const auto change = value.toObject();
		return change.value("kind") == "register-entry" &&
			   change.value("after").toObject().value("entry").toObject().value("object") == "itemCode";
	}));
	const auto before = preview.json.value("diagram").toObject();
	const auto condition = QStringList{"--if-session", before.value("sessionId").toString(),
		"--if-revision", QString::number(before.value("revision").toInteger())};
	const auto before_apply = invoke({"diagram.inspect", "--diagram", path, "--table", "public.invoice"});
	QVERIFY2(before_apply.exit_code == 0, before_apply.output.constData());
	QVERIFY(!before_apply.output.contains("itemCode"));
	QCOMPARE(before_apply.json.value("diagram").toObject().value("revision"), before.value("revision"));

	const auto applied = invoke(edit + condition);
	QVERIFY2(applied.exit_code == 0, applied.output.constData());
	QCOMPARE(applied.json.value("changes"), preview.json.value("changes"));
	const auto after = applied.json.value("diagram").toObject();
	QCOMPARE(after.value("revision").toInteger(), before.value("revision").toInteger() + 1);
	QVERIFY(after.value("dirty").toBool());

	const auto register_list = invoke({"register.list", "--diagram", path});
	QVERIFY2(register_list.exit_code == 0, register_list.output.constData());
	QCOMPARE(register_list.json.value("mode").toString(), QString("read"));
	QCOMPARE(register_list.json.value("diagram").toObject().value("revision"), after.value("revision"));
	const auto register_data = register_list.json.value("data").toObject();
	QVERIFY(register_data.value("enabled").toBool());
	const auto register_entries = register_data.value("entries").toArray();
	QVERIFY(std::any_of(register_entries.cbegin(), register_entries.cend(), [](const auto &entry) {
		const auto object = entry.toObject();
		return object.value("object") == "itemCode" && object.value("active").toBool() &&
			   !object.value("id").toString().isEmpty();
	}));
	const auto all_entries = invoke({"register.list", "--diagram", path, "--include-inactive"});
	QVERIFY2(all_entries.exit_code == 0, all_entries.output.constData());
	QVERIFY(all_entries.json.value("data").toObject().value("entries").toArray().size() >= register_entries.size());

	const auto selected = invoke({"diagram.open", "--diagram", path});
	QVERIFY2(selected.exit_code == 0, selected.output.constData());
	QCOMPARE(selected.json.value("diagram").toObject().value("sessionId"), after.value("sessionId"));
	QVERIFY(selected.json.value("diagram").toObject().value("dirty").toBool());

	const auto stale = invoke(edit + condition);
	QVERIFY2(stale.exit_code == 6, (stale.output + editor.readAllStandardError()).constData());
	QCOMPARE(stale.json.value("code").toString(), QString("stale_preview"));
	const auto rejected = invoke(edit + QStringList{"--preview"});
	QVERIFY2(rejected.exit_code == 7, rejected.output.constData());
	const auto inspected = invoke({"diagram.inspect", "--diagram", path, "--table", "public.invoice"});
	QCOMPARE(inspected.exit_code, 0);
	QVERIFY(inspected.output.contains("itemCode"));
	QCOMPARE(inspected.json.value("diagram").toObject().value("revision"), after.value("revision"));

	QVERIFY(original.open(QIODevice::ReadOnly));
	QCOMPARE(original.readAll(), saved_before);
	original.close();

	const auto duplicate_work = tmp_dir.filePath("live-cli-duplicate-tmp");
	QVERIFY(QDir().mkpath(duplicate_work));
	auto duplicate_env = env;
	duplicate_env.insert(GlobalAttributes::EnvTmpPath, duplicate_work);
	duplicate.setProcessEnvironment(duplicate_env);
	duplicate.start(CLI_GUI_BIN, {path});
	QVERIFY2(duplicate.waitForStarted(5000), qPrintable(duplicate.errorString()));
	QVERIFY2(waitForDiagrams(2), duplicate.readAllStandardError().constData());
	const QStringList save {"diagram.save", "--diagram", path, "--if-session", after.value("sessionId").toString(),
		"--if-revision", QString::number(after.value("revision").toInteger())};
	const auto blocked = invoke(save);
	QCOMPARE(blocked.exit_code, 5);
	QCOMPARE(blocked.json.value("data").toObject().value("copies").toArray().size(), 2);
	const auto blocked_open = invoke({"diagram.open", "--diagram", path});
	QCOMPARE(blocked_open.exit_code, 5);
	stop(duplicate);

	const auto saved = invoke(save);
	QVERIFY2(saved.exit_code == 0, (saved.output + editor.readAllStandardError()).constData());
	QVERIFY(!saved.json.value("diagram").toObject().value("dirty").toBool());
	QVERIFY(original.open(QIODevice::ReadOnly));
	QVERIFY(original.readAll().contains("itemCode"));
	original.close();

	DatabaseModel persisted;
	persisted.createSystemObjects(false);
	persisted.loadModel(path);
	const auto entries = persisted.getChangeRegister().entries(false);
	QVERIFY(std::any_of(entries.cbegin(), entries.cend(), [](const auto &entry) {
		return entry.object == "itemCode";
	}));

	const auto missing = invoke({"diagram.open", "--diagram", tmp_dir.filePath("missing.dbm")});
	QCOMPARE(missing.exit_code, 4);
	const auto other_path = tmp_dir.filePath("closed copy.dbm");
	QVERIFY(QFile::copy(path, other_path));
	const auto opened = invoke({"diagram.open", "--diagram", other_path});
	QVERIFY2(opened.exit_code == 0, (opened.output + editor.readAllStandardError()).constData());
	const auto opened_diagram = opened.json.value("diagram").toObject();
	QVERIFY(opened_diagram.value("sessionId") != after.value("sessionId"));
	const auto active = invoke({"diagram.inspect", "--table", "public.invoice"});
	QVERIFY2(active.exit_code == 0, active.output.constData());
	QCOMPARE(active.json.value("diagram").toObject().value("sessionId"), opened_diagram.value("sessionId"));

	const auto reselected = invoke({"diagram.open", "--diagram", path});
	QVERIFY2(reselected.exit_code == 0, reselected.output.constData());
	QCOMPARE(reselected.json.value("diagram").toObject().value("sessionId"), after.value("sessionId"));
	const auto reselected_active = invoke({"diagram.inspect", "--table", "public.invoice"});
	QVERIFY2(reselected_active.exit_code == 0, reselected_active.output.constData());
	QCOMPARE(reselected_active.json.value("diagram").toObject().value("sessionId"), after.value("sessionId"));

	const auto proposal_path = tmp_dir.filePath("proposal.dbm");
	const auto proposed = invoke({"diagram.new", "--diagram", proposal_path, "--from", path});
	QVERIFY2(proposed.exit_code == 0, proposed.output.constData());
	QVERIFY(!QFile::exists(proposal_path));
	const auto proposal = proposed.json.value("diagram").toObject();
	QVERIFY(proposal.value("dirty").toBool());
	const auto proposal_contents = invoke({"diagram.inspect", "--diagram", proposal_path, "--table", "public.invoice"});
	QVERIFY2(proposal_contents.exit_code == 0, proposal_contents.output.constData());
	QVERIFY(proposal_contents.output.contains("itemCode"));
	const auto repeat_new = invoke({"diagram.new", "--diagram", proposal_path});
	QCOMPARE(repeat_new.exit_code, 8);

	QFile competing_file(proposal_path);
	QVERIFY(competing_file.open(QIODevice::WriteOnly | QIODevice::NewOnly));
	QCOMPARE(competing_file.write("other file"), 10);
	competing_file.close();
	const QStringList proposal_save {"diagram.save", "--diagram", proposal_path,
		"--if-session", proposal.value("sessionId").toString(),
		"--if-revision", QString::number(proposal.value("revision").toInteger())};
	const auto save_conflict = invoke(proposal_save);
	QCOMPARE(save_conflict.exit_code, 8);
	QCOMPARE(save_conflict.json.value("code").toString(), QString("save_conflict"));
	QVERIFY(competing_file.open(QIODevice::ReadOnly));
	QCOMPARE(competing_file.readAll(), QByteArray("other file"));
	competing_file.close();
	QVERIFY(competing_file.remove());

	const auto saved_proposal = invoke(proposal_save);
	QVERIFY2(saved_proposal.exit_code == 0, saved_proposal.output.constData());
	QVERIFY(competing_file.open(QIODevice::ReadOnly));
	QVERIFY(competing_file.readAll().contains("itemCode"));

	const auto empty_path = tmp_dir.filePath("empty proposal.dbm");
	const auto empty = invoke({"diagram.new", "--diagram", empty_path});
	QVERIFY2(empty.exit_code == 0, empty.output.constData());
	QVERIFY(!QFile::exists(empty_path));

	const QStringList dictionary_edit {"column.add", "--diagram", path, "--table", "public.colour_d",
		"--column", "name", "--type", "varchar(120)", "--mandatory", "false"};
	const auto dictionary_preview = invoke(dictionary_edit + QStringList{"--preview"});
	QVERIFY2(dictionary_preview.exit_code == 0, dictionary_preview.output.constData());
	const auto dictionary_state = dictionary_preview.json.value("diagram").toObject();
	const auto dictionary_apply = invoke(dictionary_edit + QStringList{"--if-session",
		dictionary_state.value("sessionId").toString(), "--if-revision",
		QString::number(dictionary_state.value("revision").toInteger())});
	QVERIFY2(dictionary_apply.exit_code == 0, dictionary_apply.output.constData());

	const QStringList verify {"diagram.verify", "--diagram", path, "--table", "public.colour_d"};
	const auto verified = invoke(verify);
	QVERIFY2(verified.exit_code == 7, verified.output.constData());
	QCOMPARE(verified.json.value("code").toString(), QString("verification_issues"));
	QCOMPARE(verified.json.value("mode").toString(), QString("read"));
	QCOMPARE(verified.json.value("diagram"), dictionary_apply.json.value("diagram"));
	const auto repairs = verified.json.value("changes").toArray();
	QVERIFY2(std::any_of(repairs.cbegin(), repairs.cend(), [](const QJsonValue &item) {
		const auto object = item.toObject();
		return object.value("table").toString() == "public.colour_d" &&
			   object.value("kind").toString() == "constraint" &&
			   object.value("name").toString() == "col_name_au" &&
			   object.value("operation").toString() == "create";
	}), verified.output.constData());

	const auto checked_live = invoke({"diagram.inspect", "--diagram", path, "--table", "public.colour_d"});
	QVERIFY2(checked_live.exit_code == 0, checked_live.output.constData());
	const auto columns = checked_live.json.value("data").toObject().value("tables").toArray().at(0)
						 .toObject().value("columns").toArray();
	QVERIFY(std::any_of(columns.cbegin(), columns.cend(), [](const QJsonValue &item) {
		const auto column = item.toObject();
		return column.value("name").toString() == "name" && !column.value("mandatory").toBool();
	}));
	QCOMPARE(checked_live.json.value("diagram"), dictionary_apply.json.value("diagram"));
	const auto confirmed = invoke(verify);
	QCOMPARE(confirmed.exit_code, 7);
	QCOMPARE(confirmed.json.value("changes"), verified.json.value("changes"));

	const QStringList repair {"diagram.repair", "--diagram", path, "--table", "public.colour_d"};
	const auto repair_preview = invoke(repair + QStringList{"--preview"});
	QVERIFY2(repair_preview.exit_code == 0, repair_preview.output.constData());
	QCOMPARE(repair_preview.json.value("changes"), verified.json.value("changes"));
	const auto repair_state = repair_preview.json.value("diagram").toObject();
	const QStringList repair_condition {"--if-session", repair_state.value("sessionId").toString(),
		"--if-revision", QString::number(repair_state.value("revision").toInteger())};
	const auto repaired = invoke(repair + repair_condition);
	QVERIFY2(repaired.exit_code == 0, repaired.output.constData());
	QCOMPARE(repaired.json.value("changes"), repair_preview.json.value("changes"));
	QCOMPARE(repaired.json.value("diagram").toObject().value("revision").toInteger(),
			 repair_state.value("revision").toInteger() + 1);
	QCOMPARE(invoke(repair + repair_condition).exit_code, 6);
	const auto repaired_verify = invoke(verify);
	QCOMPARE(repaired_verify.exit_code, 7);
	QVERIFY(repaired_verify.json.value("changes").toArray().isEmpty());
	QCOMPARE(repaired_verify.json.value("diagram"), repaired.json.value("diagram"));

	const QStringList ordinal {"column.add", "--diagram", path, "--table", "public.colour_d",
		"--column", "ordinal", "--type", "varchar(80)", "--description", "Display order"};
	const auto ordinal_preview = invoke(ordinal + QStringList{"--preview"});
	QVERIFY2(ordinal_preview.exit_code == 0, ordinal_preview.output.constData());
	QCOMPARE(ordinal_preview.json.value("diagram"), repaired.json.value("diagram"));
	const auto ordinal_changes = ordinal_preview.json.value("changes").toArray();
	QVERIFY(std::any_of(ordinal_changes.cbegin(), ordinal_changes.cend(), [](const QJsonValue &item) {
		const auto object = item.toObject();
		const auto column = object.value("after").toObject().value("column").toObject();
		return object.value("name") == "ordinal" && column.value("mandatory").toBool() &&
			   column.value("type") == "integer" && column.value("description") == "Display order";
	}));
	QVERIFY(std::any_of(ordinal_changes.cbegin(), ordinal_changes.cend(), [](const QJsonValue &item) {
		const auto object = item.toObject();
		return object.value("name") == "col_ordinal_au" && object.value("kind") == "constraint";
	}));
	const auto ordinal_state = ordinal_preview.json.value("diagram").toObject();
	const auto ordinal_add = invoke(ordinal + QStringList{"--if-session",
		ordinal_state.value("sessionId").toString(), "--if-revision",
		QString::number(ordinal_state.value("revision").toInteger())});
	QVERIFY2(ordinal_add.exit_code == 0, ordinal_add.output.constData());
	QCOMPARE(ordinal_add.json.value("changes"), ordinal_preview.json.value("changes"));

	const QStringList update_column {"column.update", "--diagram", path, "--table", "public.invoice", "--column", "label"};
	const auto invalid_update = invoke(update_column + QStringList{"--type", "integer", "--preview"});
	QCOMPARE(invalid_update.exit_code, 7);
	const auto conflict_update = invoke(update_column + QStringList{"--default", "'label'", "--clear-default", "--preview"});
	QCOMPARE(conflict_update.exit_code, 2);
	const auto rename = update_column + QStringList{"--new-name", "displayLabel", "--type", "varchar(90)",
													"--mandatory", "true", "--default", "'label'", "--description", "Display label"};
	const auto rename_preview = invoke(rename + QStringList{"--preview"});
	QVERIFY2(rename_preview.exit_code == 0, rename_preview.output.constData());
	QCOMPARE(rename_preview.json.value("diagram"), ordinal_add.json.value("diagram"));
	const auto rename_changes = rename_preview.json.value("changes").toArray();
	for(const auto &table_name : {QStringLiteral("public.invoice"), QStringLiteral("public.invoice_l")})
	{
		const auto created = std::find_if(rename_changes.cbegin(), rename_changes.cend(), [&](const QJsonValue &item) {
			const auto object = item.toObject();
			return object.value("table") == table_name && object.value("name") == "displayLabel";
		});
		QVERIFY2(created != rename_changes.cend(), rename_preview.output.constData());
		const auto fields = created->toObject().value("after").toObject().value("column").toObject();
		const bool owner = table_name == "public.invoice";
		QCOMPARE(fields.value("mandatory").toBool(), owner);
		QCOMPARE(fields.value("default").toString(), owner ? QString("'label'") : QString());
		QVERIFY(fields.value("type").toString().contains("90"));
	}
	const auto update_state = rename_preview.json.value("diagram").toObject();
	const auto renamed = invoke(rename + QStringList{"--if-session",
		update_state.value("sessionId").toString(), "--if-revision",
		QString::number(update_state.value("revision").toInteger())});
	QVERIFY2(renamed.exit_code == 0, renamed.output.constData());
	QCOMPARE(renamed.json.value("changes"), rename_preview.json.value("changes"));

	const QStringList remove_translation {"translation.remove", "--diagram", path, "--table", "public.invoice"};
	const auto remove_preview = invoke(remove_translation + QStringList{"--preview"});
	QVERIFY2(remove_preview.exit_code == 0, remove_preview.output.constData());
	QCOMPARE(remove_preview.json.value("diagram"), renamed.json.value("diagram"));
	const auto removal = remove_preview.json.value("changes").toArray();
	QVERIFY(std::any_of(removal.cbegin(), removal.cend(), [](const QJsonValue &item) {
		const auto object = item.toObject();
		return object.value("kind") == "table" && object.value("name") == "public.invoice_l" &&
			   object.value("operation") == "remove";
	}));
	const auto still_open = invoke({"diagram.inspect", "--diagram", path, "--table", "public.invoice_l"});
	QVERIFY2(still_open.exit_code == 0, still_open.output.constData());

	const auto removal_state = remove_preview.json.value("diagram").toObject();
	const QStringList removal_condition {"--if-session", removal_state.value("sessionId").toString(),
		"--if-revision", QString::number(removal_state.value("revision").toInteger())};
	const auto removed = invoke(remove_translation + removal_condition);
	QVERIFY2(removed.exit_code == 0, removed.output.constData());
	QCOMPARE(removed.json.value("changes"), remove_preview.json.value("changes"));
	QVERIFY(removed.json.value("diagram").toObject().value("revision").toInteger() >
			removal_state.value("revision").toInteger());
	QCOMPARE(invoke(remove_translation + removal_condition).exit_code, 6);
	QCOMPARE(invoke(remove_translation + QStringList{"--preview"}).exit_code, 4);
	QCOMPARE(invoke({"diagram.inspect", "--diagram", path, "--table", "public.invoice_l"}).exit_code, 4);
	const auto source = invoke({"diagram.inspect", "--diagram", path, "--table", "public.invoice"});
	QVERIFY2(source.exit_code == 0 && source.output.contains("displayLabel"), source.output.constData());
	const auto registered_removal = invoke({"register.list", "--diagram", path});
	QVERIFY2(registered_removal.exit_code == 0, registered_removal.output.constData());
	const auto after_removal = registered_removal.json.value("data").toObject().value("entries").toArray();
	QVERIFY(std::any_of(after_removal.cbegin(), after_removal.cend(), [](const QJsonValue &item) {
		const auto entry = item.toObject();
		return entry.value("kind") == "delete-table" && entry.value("before") == "public.invoice_l" &&
			   entry.value("active").toBool();
	}));
	QVERIFY(original.open(QIODevice::ReadOnly));
	QVERIFY(original.readAll().contains("invoice_l"));
	original.close();

	const auto preconditions = [](const QJsonObject &result) {
		const auto state = result.value("diagram").toObject();
		return QStringList{"--if-session", state.value("sessionId").toString(),
						   "--if-revision", QString::number(state.value("revision").toInteger())};
	};
	const QStringList create_translation {"translation.create", "--diagram", path, "--table", "public.invoice"};
	QCOMPARE(invoke(create_translation + QStringList{"--preview"}).exit_code, 2);
	QCOMPARE(invoke(create_translation + QStringList{"--columns", "inv_", "--preview"}).exit_code, 7);
	const auto recreate = create_translation + QStringList{"--columns", "itemCode, displayLabel"};
	const auto create_preview = invoke(recreate + QStringList{"--preview"});
	QVERIFY2(create_preview.exit_code == 0, create_preview.output.constData());
	QCOMPARE(create_preview.json.value("diagram"), removed.json.value("diagram"));
	QCOMPARE(invoke({"diagram.inspect", "--diagram", path, "--table", "public.invoice_l"}).exit_code, 4);
	const auto created_translation = invoke(recreate + preconditions(create_preview.json));
	QVERIFY2(created_translation.exit_code == 0, created_translation.output.constData());
	QCOMPARE(created_translation.json.value("changes"), create_preview.json.value("changes"));
	QCOMPARE(invoke(recreate + QStringList{"--preview"}).exit_code, 7);

	const auto translated_fields = [&](const QString &table_name) {
		const auto inspected = invoke({"diagram.inspect", "--diagram", path, "--table", table_name});
		return inspected.json.value("data").toObject().value("tables").toArray().at(0).toObject().value("columns").toArray();
	};
	const auto fields = translated_fields("public.invoice_l");
	QVERIFY(fields.size() >= 5);
	QCOMPARE(fields.at(0).toObject().value("name").toString(), QString("inv_l_"));
	QCOMPARE(fields.at(1).toObject().value("name").toString(), QString("inv__"));
	QCOMPARE(fields.at(2).toObject().value("name").toString(), QString("languageCode"));
	QCOMPARE(fields.at(3).toObject().value("name").toString(), QString("displayLabel"));
	QVERIFY(!fields.at(3).toObject().value("mandatory").toBool());
	QCOMPARE(fields.at(4).toObject().value("name").toString(), QString("itemCode"));
	QVERIFY(!fields.at(4).toObject().value("mandatory").toBool());

	const QStringList update_translation {"translation.update", "--diagram", path, "--table", "public.invoice"};
	QCOMPARE(invoke(update_translation + QStringList{"--preview"}).exit_code, 2);
	QCOMPARE(invoke(update_translation + QStringList{"--add-columns", "memo", "--remove-columns", "memo", "--preview"}).exit_code, 2);
	QCOMPARE(invoke(update_translation + QStringList{"--add-columns", "memo,missing", "--remove-columns", "displayLabel", "--preview"}).exit_code, 7);
	const auto replace_fields = update_translation + QStringList{"--add-columns", "memo", "--remove-columns", "displayLabel"};
	const auto fields_preview = invoke(replace_fields + QStringList{"--preview"});
	QVERIFY2(fields_preview.exit_code == 0, fields_preview.output.constData());
	QCOMPARE(fields_preview.json.value("diagram"), created_translation.json.value("diagram"));
	QCOMPARE(translated_fields("public.invoice_l"), fields);
	const auto changed_translation = invoke(replace_fields + preconditions(fields_preview.json));
	QVERIFY2(changed_translation.exit_code == 0, changed_translation.output.constData());
	QCOMPARE(changed_translation.json.value("changes"), fields_preview.json.value("changes"));
	QCOMPARE(invoke(replace_fields + preconditions(fields_preview.json)).exit_code, 6);
	const auto updated_fields = translated_fields("public.invoice_l");
	const auto contains_field = [](const QJsonArray &values, const QString &name) {
		return std::any_of(values.cbegin(), values.cend(), [&](const QJsonValue &item) {
			return item.toObject().value("name") == name;
		});
	};
	QVERIFY(contains_field(updated_fields, "memo") && contains_field(updated_fields, "itemCode"));
	QVERIFY(!contains_field(updated_fields, "displayLabel"));
	QVERIFY(contains_field(translated_fields("public.invoice"), "displayLabel"));

	const auto unchanged = invoke(replace_fields + preconditions(changed_translation.json));
	QVERIFY2(unchanged.exit_code == 0, unchanged.output.constData());
	QVERIFY(unchanged.json.value("changes").toArray().isEmpty());
	QCOMPARE(unchanged.json.value("diagram"), changed_translation.json.value("diagram"));

	const QStringList translate_dictionary {"translation.create", "--diagram", path, "--table", "public.colour_d", "--columns", "name"};
	const auto dictionary_translation = invoke(translate_dictionary + QStringList{"--preview"});
	QVERIFY2(dictionary_translation.exit_code == 0, dictionary_translation.output.constData());
	const auto dictionary_changes = dictionary_translation.json.value("changes").toArray();
	QVERIFY(std::any_of(dictionary_changes.cbegin(), dictionary_changes.cend(), [](const QJsonValue &item) {
		const auto change = item.toObject();
		return change.value("table") == "public.colour_l" && change.value("kind") == "constraint" &&
			   change.value("name") == "col_l_name_au";
	}));
	const auto dictionary_created = invoke(translate_dictionary + preconditions(dictionary_translation.json));
	QVERIFY2(dictionary_created.exit_code == 0, dictionary_created.output.constData());
	QCOMPARE(dictionary_created.json.value("changes"), dictionary_translation.json.value("changes"));
	QVERIFY(original.open(QIODevice::ReadOnly));
	QVERIFY(!original.readAll().contains("colour_l"));
	original.close();

	const auto register_entries_now = [&]() {
		return invoke({"register.list", "--diagram", path, "--include-inactive"}).json
			.value("data").toObject().value("entries").toArray();
	};
	const auto register_before = register_entries_now();
	const auto instruction = QStringList{"register.instruction.add", "--diagram", path, "--text", "Backfill item codes"};
	const auto instruction_preview = invoke(instruction + QStringList{"--preview"});
	QVERIFY2(instruction_preview.exit_code == 0, instruction_preview.output.constData());
	QCOMPARE(register_entries_now(), register_before);
	const auto instruction_added = invoke(instruction + preconditions(instruction_preview.json));
	QVERIFY2(instruction_added.exit_code == 0, instruction_added.output.constData());
	QCOMPARE(instruction_added.json.value("changes"), instruction_preview.json.value("changes"));
	const auto instruction_id = instruction_added.json.value("data").toObject().value("entry").toString();
	QVERIFY(!instruction_id.isEmpty());

	const QStringList edit_instruction {"register.instruction.set", "--diagram", path, "--entry",
										instruction_id, "--text", "Backfill item codes before deployment"};
	const auto edit_preview = invoke(edit_instruction + QStringList{"--preview"});
	QVERIFY2(edit_preview.exit_code == 0, edit_preview.output.constData());
	const auto instruction_edited = invoke(edit_instruction + preconditions(edit_preview.json));
	QVERIFY2(instruction_edited.exit_code == 0, instruction_edited.output.constData());
	QCOMPARE(instruction_edited.json.value("changes"), edit_preview.json.value("changes"));

	const auto first_id = register_before.at(0).toObject().value("id").toString();
	QVERIFY(!first_id.isEmpty());
	const QStringList move_instruction {"register.move", "--diagram", path, "--entry", instruction_id, "--before", first_id};
	const auto move_preview = invoke(move_instruction + QStringList{"--preview"});
	QVERIFY2(move_preview.exit_code == 0, move_preview.output.constData());
	const auto instruction_moved = invoke(move_instruction + preconditions(move_preview.json));
	QVERIFY2(instruction_moved.exit_code == 0, instruction_moved.output.constData());
	QCOMPARE(instruction_moved.json.value("changes"), move_preview.json.value("changes"));
	QCOMPARE(register_entries_now().at(0).toObject().value("id").toString(), instruction_id);

	const QStringList remove_instruction {"register.instruction.remove", "--diagram", path, "--entry", instruction_id};
	const auto clear_preview = invoke(remove_instruction + QStringList{"--preview"});
	QVERIFY2(clear_preview.exit_code == 0, clear_preview.output.constData());
	const auto cleared_instruction = invoke(remove_instruction + preconditions(clear_preview.json));
	QVERIFY2(cleared_instruction.exit_code == 0, cleared_instruction.output.constData());
	QCOMPARE(cleared_instruction.json.value("changes"), clear_preview.json.value("changes"));
	QCOMPARE(register_entries_now(), register_before);

	const QStringList mark_draft {"register.draft", "--diagram", path, "--table", "public.colour_l", "--draft", "true"};
	const auto draft_preview = invoke(mark_draft + QStringList{"--preview"});
	QVERIFY2(draft_preview.exit_code == 0, draft_preview.output.constData());
	QVERIFY(!draft_preview.json.value("changes").toArray().isEmpty());
	const auto drafted = invoke(mark_draft + preconditions(draft_preview.json));
	QVERIFY2(drafted.exit_code == 0, drafted.output.constData());
	QCOMPARE(drafted.json.value("changes"), draft_preview.json.value("changes"));
	const auto already_draft = invoke(mark_draft + preconditions(drafted.json));
	QVERIFY2(already_draft.exit_code == 0, already_draft.output.constData());
	QVERIFY(already_draft.json.value("changes").toArray().isEmpty());
	QCOMPARE(already_draft.json.value("diagram"), drafted.json.value("diagram"));

	const auto before_revert = register_entries_now();
	const auto rename_entry = std::find_if(before_revert.cbegin(), before_revert.cend(), [](const QJsonValue &item) {
		const auto entry = item.toObject();
		return entry.value("kind") == "rename-column" && entry.value("table") == "public.invoice" &&
			   entry.value("before") == "label" && entry.value("active").toBool();
	});
	QVERIFY(rename_entry != before_revert.cend());
	const QStringList revert {"register.revert", "--diagram", path, "--entry", rename_entry->toObject().value("id").toString()};
	const auto revert_preview = invoke(revert + QStringList{"--preview"});
	QVERIFY2(revert_preview.exit_code == 0, revert_preview.output.constData());
	QVERIFY(contains_field(translated_fields("public.invoice"), "displayLabel"));
	const auto reverted = invoke(revert + preconditions(revert_preview.json));
	QVERIFY2(reverted.exit_code == 0, reverted.output.constData());
	QCOMPARE(reverted.json.value("changes"), revert_preview.json.value("changes"));
	QVERIFY(contains_field(translated_fields("public.invoice"), "label"));
	QVERIFY(!contains_field(translated_fields("public.invoice"), "displayLabel"));

	const QStringList mark_column_draft {"register.draft", "--diagram", path, "--table", "public.invoice",
										 "--column", "itemCode", "--draft", "true"};
	const auto column_draft_preview = invoke(mark_column_draft + QStringList{"--preview"});
	QVERIFY2(column_draft_preview.exit_code == 0, column_draft_preview.output.constData());
	const auto column_drafted = invoke(mark_column_draft + preconditions(column_draft_preview.json));
	QVERIFY2(column_drafted.exit_code == 0, column_drafted.output.constData());
	QCOMPARE(column_drafted.json.value("changes"), column_draft_preview.json.value("changes"));
	const auto draft_entries = register_entries_now();
	QVERIFY(std::any_of(draft_entries.cbegin(), draft_entries.cend(), [](const QJsonValue &item) {
		const auto entry = item.toObject();
		return entry.value("object") == "itemCode" && entry.value("columnDraft").toBool();
	}));
	const QStringList block_pk_draft {"register.draft", "--diagram", path, "--table", "public.invoice",
									 "--column", "inv_", "--draft", "true", "--preview"};
	QCOMPARE(invoke(block_pk_draft).exit_code, 7);

	const QStringList convert {"module.update", "--diagram", path, "--table", "public.invoice", "--kind", "register"};
	const auto convert_preview = invoke(convert + QStringList{"--preview"});
	QVERIFY2(convert_preview.exit_code == 0, convert_preview.output.constData());
	QVERIFY(contains_field(translated_fields("public.invoice"), "memo"));
	const auto converted = invoke(convert + preconditions(convert_preview.json));
	QVERIFY2(converted.exit_code == 0, converted.output.constData());
	QCOMPARE(converted.json.value("changes"), convert_preview.json.value("changes"));
	QCOMPARE(invoke({"diagram.inspect", "--diagram", path, "--table", "public.invoice"}).exit_code, 4);
	QVERIFY(contains_field(translated_fields("public.invoice_r"), "inv_"));
	QVERIFY(contains_field(translated_fields("public.invoice_l"), "itemCode"));
	const auto invalid_kind = invoke({"module.update", "--diagram", path, "--table", "public.invoice_r",
									  "--kind", "dictionary", "--preview"});
	QCOMPARE(invalid_kind.exit_code, 2);
	const QStringList return_to_business {"module.update", "--diagram", path, "--table", "public.invoice_r", "--kind", "business",
										  "--description", "Customer invoice"};
	const auto business_preview = invoke(return_to_business + QStringList{"--preview"});
	QVERIFY2(business_preview.exit_code == 0, business_preview.output.constData());
	const auto business = invoke(return_to_business + preconditions(business_preview.json));
	QVERIFY2(business.exit_code == 0, business.output.constData());
	QCOMPARE(business.json.value("changes"), business_preview.json.value("changes"));
	QVERIFY(contains_field(translated_fields("public.invoice"), "inv_"));

	const QStringList remove_module {"module.remove", "--diagram", path, "--table", "public.colour_d"};
	const auto module_removal_preview = invoke(remove_module + QStringList{"--preview"});
	QVERIFY2(module_removal_preview.exit_code == 0, module_removal_preview.output.constData());
	QVERIFY(contains_field(translated_fields("public.colour_l"), "name"));
	const auto module_removed = invoke(remove_module + preconditions(module_removal_preview.json));
	QVERIFY2(module_removed.exit_code == 0, module_removed.output.constData());
	QCOMPARE(module_removed.json.value("changes"), module_removal_preview.json.value("changes"));
	QCOMPARE(invoke({"diagram.inspect", "--diagram", path, "--table", "public.colour_d"}).exit_code, 4);
	QCOMPARE(invoke({"diagram.inspect", "--diagram", path, "--table", "public.colour_l"}).exit_code, 4);
	QVERIFY(contains_field(translated_fields("public.invoice"), "inv_"));
	QVERIFY(original.open(QIODevice::ReadOnly));
	QVERIFY(original.readAll().contains("colour_d"));
	original.close();

	const QStringList reference {"relationship.create", "--diagram", path, "--kind", "reference",
								 "--from", "public.invoice", "--to", "public.partner", "--role", "approver"};
	const auto reference_preview = invoke(reference + QStringList{"--preview"});
	QVERIFY2(reference_preview.exit_code == 0, reference_preview.output.constData());
	QVERIFY(!contains_field(translated_fields("public.invoice"), "par_approver"));
	const auto reference_created = invoke(reference + preconditions(reference_preview.json));
	QVERIFY2(reference_created.exit_code == 0, reference_created.output.constData());
	QCOMPARE(reference_created.json.value("changes"), reference_preview.json.value("changes"));
	QVERIFY(contains_field(translated_fields("public.invoice"), "par_approver"));
	const auto reference_fk = Mdm::foreignKeyConstraintName("inv", "par_approver");

	const QStringList update_relation {"relationship.update", "--diagram", path, "--fk-table", "public.invoice",
									   "--fk-constraint", reference_fk, "--mandatory", "true"};
	const auto relation_preview = invoke(update_relation + QStringList{"--preview"});
	QVERIFY2(relation_preview.exit_code == 0, relation_preview.output.constData());
	const auto relation_updated = invoke(update_relation + preconditions(relation_preview.json));
	QVERIFY2(relation_updated.exit_code == 0, relation_updated.output.constData());
	QCOMPARE(relation_updated.json.value("changes"), relation_preview.json.value("changes"));

	const QStringList ownership {"relationship.update", "--diagram", path, "--fk-table", "public.invoice",
								  "--fk-constraint", reference_fk, "--kind", "ownership"};
	const auto ownership_preview = invoke(ownership + QStringList{"--preview"});
	QVERIFY2(ownership_preview.exit_code == 0, ownership_preview.output.constData());
	const auto ownership_created = invoke(ownership + preconditions(ownership_preview.json));
	QVERIFY2(ownership_created.exit_code == 0, ownership_created.output.constData());
	QCOMPARE(ownership_created.json.value("changes"), ownership_preview.json.value("changes"));
	QVERIFY(contains_field(translated_fields("public.invoice"), "par__approver"));

	const QStringList remove_relation {"relationship.remove", "--diagram", path, "--fk-table", "public.invoice",
									   "--fk-constraint", Mdm::foreignKeyConstraintName("inv", "par__approver")};
	const auto disconnect_preview = invoke(remove_relation + QStringList{"--preview"});
	QVERIFY2(disconnect_preview.exit_code == 0, disconnect_preview.output.constData());
	const auto disconnected = invoke(remove_relation + preconditions(disconnect_preview.json));
	QVERIFY2(disconnected.exit_code == 0, disconnected.output.constData());
	QCOMPARE(disconnected.json.value("changes"), disconnect_preview.json.value("changes"));
	QVERIFY(!contains_field(translated_fields("public.invoice"), "par__approver"));

	const QStringList membership {"relationship.create", "--diagram", path, "--kind", "membership",
								  "--from", "public.partner", "--to", "public.invoice"};
	const auto membership_preview = invoke(membership + QStringList{"--preview"});
	QVERIFY2(membership_preview.exit_code == 0, membership_preview.output.constData());
	const auto membership_created = invoke(membership + preconditions(membership_preview.json));
	QVERIFY2(membership_created.exit_code == 0, membership_created.output.constData());
	QCOMPARE(membership_created.json.value("changes"), membership_preview.json.value("changes"));
	QVERIFY(contains_field(translated_fields("public.par_invoice"), "parinv_"));
	QVERIFY(contains_field(translated_fields("public.par_invoice_l"), "itemCode"));

	const QStringList remove_membership {"relationship.remove", "--diagram", path, "--parent", "public.partner",
										 "--child", "public.par_invoice"};
	const auto detach_preview = invoke(remove_membership + QStringList{"--preview"});
	QVERIFY2(detach_preview.exit_code == 0, detach_preview.output.constData());
	const auto detached = invoke(remove_membership + preconditions(detach_preview.json));
	QVERIFY2(detached.exit_code == 0, detached.output.constData());
	QCOMPARE(detached.json.value("changes"), detach_preview.json.value("changes"));

	const QStringList move {"module.move", "--diagram", path, "--table", "public.invoice", "--parent", "public.partner"};
	const auto module_move_preview = invoke(move + QStringList{"--preview"});
	QVERIFY2(module_move_preview.exit_code == 0, module_move_preview.output.constData());
	const auto moved = invoke(move + preconditions(module_move_preview.json));
	QVERIFY2(moved.exit_code == 0, moved.output.constData());
	QCOMPARE(moved.json.value("changes"), module_move_preview.json.value("changes"));
	const QStringList restore_root {"module.move", "--diagram", path, "--table", "public.par_invoice", "--to-root"};
	const auto root_preview = invoke(restore_root + QStringList{"--preview"});
	QVERIFY2(root_preview.exit_code == 0, root_preview.output.constData());
	const auto moved_to_root = invoke(restore_root + preconditions(root_preview.json));
	QVERIFY2(moved_to_root.exit_code == 0, moved_to_root.output.constData());
	QCOMPARE(moved_to_root.json.value("changes"), root_preview.json.value("changes"));
	QVERIFY(contains_field(translated_fields("public.invoice_l"), "itemCode"));

	const auto invalid_connection = tmp_dir.filePath("invalid-projection-connection.json");
	QFile connection_file(invalid_connection);
	QVERIFY(connection_file.open(QIODevice::WriteOnly));
	QCOMPARE(connection_file.write("[]"), 2);
	connection_file.close();
	for(const auto &action : {QStringLiteral("projection.reset"), QStringLiteral("projection.update")})
	{
		QCOMPARE(invoke({action, "--diagram", path, "--preview"}).exit_code, 2);
		const QStringList projection {action, "--diagram", path, "--connection-info", invalid_connection};
		const auto before_projection = invoke({"diagram.inspect", "--diagram", path});
		const auto failed_preview = invoke(projection + QStringList{"--preview"});
		QCOMPARE(failed_preview.exit_code, 7);
		QCOMPARE(failed_preview.json.value("diagram"), before_projection.json.value("diagram"));
		const auto failed_apply = invoke(projection + preconditions(before_projection.json));
		QCOMPARE(failed_apply.exit_code, 7);
		const auto after_projection = invoke({"diagram.inspect", "--diagram", path});
		QCOMPARE(after_projection.json.value("diagram"), before_projection.json.value("diagram"));
		QCOMPARE(after_projection.json.value("data"), before_projection.json.value("data"));
	}

	const QStringList schema_create {"schema.create", "--diagram", path, "--schema", "cli_assets", "--description", "CLI schema"};
	const auto schema_preview = invoke(schema_create + QStringList{"--preview"});
	QVERIFY2(schema_preview.exit_code == 0, schema_preview.output.constData());
	const auto schema_created = invoke(schema_create + preconditions(schema_preview.json));
	QVERIFY2(schema_created.exit_code == 0, schema_created.output.constData());
	QCOMPARE(schema_created.json.value("changes"), schema_preview.json.value("changes"));
	const QStringList schema_update {"schema.update", "--diagram", path, "--schema", "cli_assets",
									 "--new-name", "cli_data", "--description", "CLI data"};
	const auto schema_update_preview = invoke(schema_update + QStringList{"--preview"});
	QVERIFY2(schema_update_preview.exit_code == 0, schema_update_preview.output.constData());
	const auto schema_updated = invoke(schema_update + preconditions(schema_update_preview.json));
	QVERIFY2(schema_updated.exit_code == 0, schema_updated.output.constData());
	QCOMPARE(schema_updated.json.value("changes"), schema_update_preview.json.value("changes"));

	const auto spec_file = tmp_dir.filePath("domain-checks.json");
	QFile specification(spec_file);
	QVERIFY(specification.open(QIODevice::WriteOnly));
	QVERIFY(specification.write(QJsonDocument(QJsonObject{{"checks", QJsonObject{{"positive_c", "VALUE > 0"}}}}).toJson()) > 0);
	specification.close();
	const QStringList domain_create {"domain.create", "--diagram", path, "--domain", "cli_data.status_code",
									  "--type", "integer", "--mandatory", "true", "--default", "1", "--spec-json", spec_file};
	const auto domain_preview = invoke(domain_create + QStringList{"--preview"});
	QVERIFY2(domain_preview.exit_code == 0, domain_preview.output.constData());
	QVERIFY(domain_preview.output.contains("positive_c"));
	const auto domain_created = invoke(domain_create + preconditions(domain_preview.json));
	QVERIFY2(domain_created.exit_code == 0, domain_created.output.constData());
	QCOMPARE(domain_created.json.value("changes"), domain_preview.json.value("changes"));

	const QStringList domain_update {"domain.update", "--diagram", path, "--domain", "cli_data.status_code",
									  "--new-name", "state_code", "--mandatory", "false", "--clear-default"};
	const auto domain_update_preview = invoke(domain_update + QStringList{"--preview"});
	QVERIFY2(domain_update_preview.exit_code == 0, domain_update_preview.output.constData());
	const auto domain_updated = invoke(domain_update + preconditions(domain_update_preview.json));
	QVERIFY2(domain_updated.exit_code == 0, domain_updated.output.constData());
	QCOMPARE(domain_updated.json.value("changes"), domain_update_preview.json.value("changes"));

	const QStringList schema_remove {"schema.remove", "--diagram", path, "--schema", "cli_data"};
	const auto blocked_schema = invoke(schema_remove + QStringList{"--preview"});
	QCOMPARE(blocked_schema.exit_code, 7);
	const QStringList domain_remove {"domain.remove", "--diagram", path, "--domain", "cli_data.state_code"};
	const auto domain_remove_preview = invoke(domain_remove + QStringList{"--preview"});
	QVERIFY2(domain_remove_preview.exit_code == 0, domain_remove_preview.output.constData());
	const auto domain_removed = invoke(domain_remove + preconditions(domain_remove_preview.json));
	QVERIFY2(domain_removed.exit_code == 0, domain_removed.output.constData());
	QCOMPARE(domain_removed.json.value("changes"), domain_remove_preview.json.value("changes"));

	const auto schema_remove_preview = invoke(schema_remove + QStringList{"--preview"});
	QVERIFY2(schema_remove_preview.exit_code == 0, schema_remove_preview.output.constData());
	const auto schema_removed = invoke(schema_remove + preconditions(schema_remove_preview.json));
	QVERIFY2(schema_removed.exit_code == 0, schema_removed.output.constData());
	QCOMPARE(schema_removed.json.value("changes"), schema_remove_preview.json.value("changes"));

	const auto index_file = tmp_dir.filePath("index.json");
	QFile index_specification(index_file);
	QVERIFY(index_specification.open(QIODevice::WriteOnly));
	QVERIFY(index_specification.write(R"JSON({
		"keys": [{"expression": "lower(memo)", "order": "DESC", "nulls": "LAST"}, {"column": "inv_"}],
		"method": "btree", "include": ["itemCode"], "where": "memo IS NOT NULL", "unique": true
	})JSON") > 0);
	index_specification.close();
	const QStringList index_create {"index.create", "--diagram", path, "--table", "public.invoice",
									 "--index", "inv_memo_i", "--spec-json", index_file};
	const auto index_preview = invoke(index_create + QStringList{"--preview"});
	QVERIFY2(index_preview.exit_code == 0, index_preview.output.constData());
	QVERIFY(index_preview.output.contains("lower(memo)"));
	QVERIFY(index_preview.output.contains("memo IS NOT NULL"));
	const auto index_created = invoke(index_create + preconditions(index_preview.json));
	QVERIFY2(index_created.exit_code == 0, index_created.output.constData());
	QCOMPARE(index_created.json.value("changes"), index_preview.json.value("changes"));

	QVERIFY(index_specification.open(QIODevice::WriteOnly | QIODevice::Truncate));
	QVERIFY(index_specification.write(R"JSON({"include": null, "where": null, "unique": false})JSON") > 0);
	index_specification.close();
	const QStringList index_update {"index.update", "--diagram", path, "--table", "public.invoice",
									 "--index", "inv_memo_i", "--new-name", "inv_search_i", "--spec-json", index_file};
	const auto index_update_preview = invoke(index_update + QStringList{"--preview"});
	QVERIFY2(index_update_preview.exit_code == 0, index_update_preview.output.constData());
	const auto index_updated = invoke(index_update + preconditions(index_update_preview.json));
	QVERIFY2(index_updated.exit_code == 0, index_updated.output.constData());
	QCOMPARE(index_updated.json.value("changes"), index_update_preview.json.value("changes"));

	const QStringList index_remove {"index.remove", "--diagram", path, "--table", "public.invoice", "--index", "inv_search_i"};
	const auto index_remove_preview = invoke(index_remove + QStringList{"--preview"});
	QVERIFY2(index_remove_preview.exit_code == 0, index_remove_preview.output.constData());
	QVERIFY(index_remove_preview.output.contains("lower(memo)"));
	QVERIFY(!index_remove_preview.output.contains("memo IS NOT NULL"));
	QVERIFY(!index_remove_preview.output.contains("itemCode"));
	const auto index_removed = invoke(index_remove + preconditions(index_remove_preview.json));
	QVERIFY2(index_removed.exit_code == 0, index_removed.output.constData());
	QCOMPARE(index_removed.json.value("changes"), index_remove_preview.json.value("changes"));

	const auto compareEdit = [&](const QStringList &arguments, const QList<QByteArray> &expected,
								 const QJsonObject &expected_geometry = {}) {
		const auto preview = invoke(arguments + QStringList{"--preview"});
		QVERIFY2(preview.exit_code == 0, preview.output.constData());
		const auto applied = invoke(arguments + preconditions(preview.json));
		QVERIFY2(applied.exit_code == 0, applied.output.constData());
		QCOMPARE(applied.json.value("changes"), preview.json.value("changes"));
		if(!expected_geometry.isEmpty())
		{
			const auto geometry = preview.json.value("data").toObject().value("geometry").toObject();
			QCOMPARE(applied.json.value("data"), preview.json.value("data"));
			QCOMPARE(geometry.size(), 4);
			for(auto it = expected_geometry.constBegin(); it != expected_geometry.constEnd(); ++it)
				QCOMPARE(geometry.value(it.key()), it.value());
		}
		for(const auto &value : expected)
			QVERIFY2(preview.output.contains(value), preview.output.constData());
	};
	const QStringList invoice_table {"--diagram", path, "--table", "public.invoice"};
	const QStringList check_name {"--constraint", "memo_nonBlank_sc"};
	compareEdit(QStringList{"constraint.create"} + invoice_table + check_name +
				QStringList{"--kind", "check", "--columns", "memo", "--preset", "nonBlank"}, {"btrim"});
	compareEdit(QStringList{"constraint.update"} + invoice_table + check_name +
				QStringList{"--new-name", "memoLength_c", "--expression", "length(memo) < 500"},
				{"memoLength_c", "length(memo)"});
	compareEdit(QStringList{"constraint.remove"} + invoice_table + QStringList{"--constraint", "memoLength_c"},
				{"memoLength_c"});

	const QStringList unique_name {"--constraint", "inv_itemCode_u"};
	compareEdit(QStringList{"constraint.create"} + invoice_table + unique_name +
				QStringList{"--kind", "unique", "--columns", "itemCode", "--nulls-not-distinct", "true"},
				{"inv_itemCode_u", "nulls-not-distinct"});
	compareEdit(QStringList{"constraint.update"} + invoice_table + unique_name +
				QStringList{"--columns", "itemCode,memo", "--nulls-not-distinct", "false"}, {"memo"});
	compareEdit(QStringList{"constraint.remove"} + invoice_table + unique_name, {"inv_itemCode_u"});

	for(const auto &name : {QStringLiteral("startDay"), QStringLiteral("endDay")})
		compareEdit(QStringList{"column.add"} + invoice_table + QStringList{"--column", name, "--type", "date"}, {name.toUtf8()});
	const QStringList exclude_name {"--constraint", "inv_booking_e"};
	const QStringList overlap {"--preset", "no-overlap", "--lower-column", "startDay", "--upper-column", "endDay"};
	compareEdit(QStringList{"constraint.create"} + invoice_table + exclude_name + QStringList{"--kind", "exclude"} + overlap,
				{"daterange"});
	compareEdit(QStringList{"constraint.update"} + invoice_table + exclude_name + overlap +
				QStringList{"--partition-columns", "inv_"}, {"btree_gist", "daterange"});

	const auto exclusion_file = tmp_dir.filePath("exclusion.json");
	QFile exclusion_specification(exclusion_file);
	QVERIFY(exclusion_specification.open(QIODevice::WriteOnly));
	QVERIFY(exclusion_specification.write(R"JSON({
		"method": "gist", "elements": [{"column": "inv_", "operator": "="}], "where": "memo IS NOT NULL"
	})JSON") > 0);
	exclusion_specification.close();
	compareEdit(QStringList{"constraint.update"} + invoice_table + exclude_name +
				QStringList{"--spec-json", exclusion_file}, {"memo IS NOT NULL"});
	compareEdit(QStringList{"constraint.remove"} + invoice_table + exclude_name, {"inv_booking_e"});

	const auto fields_file = tmp_dir.filePath("standard-fields.json");
	QFile fields_specification(fields_file);
	QVERIFY(fields_specification.open(QIODevice::WriteOnly));
	QVERIFY(fields_specification.write(R"JSON({"fields": {
		"effectiveDate": {"enabled": true, "mandatory": true}, "expiryDate": {"enabled": true}
	}})JSON") > 0);
	fields_specification.close();
	const QStringList edit_fields = QStringList{"module.standard-fields"} + invoice_table + QStringList{"--spec-json", fields_file};
	compareEdit(edit_fields, {"effectiveDate", "expiryDate", "daterange"});

	const auto fields_unchanged = invoke(edit_fields + QStringList{"--preview"});
	QVERIFY2(fields_unchanged.exit_code == 0, fields_unchanged.output.constData());
	QVERIFY(fields_unchanged.json.value("changes").toArray().isEmpty());
	QVERIFY(fields_specification.open(QIODevice::WriteOnly | QIODevice::Truncate));
	QVERIFY(fields_specification.write(R"JSON({"fields": {"expiryDate": {"enabled": false}}})JSON") > 0);
	fields_specification.close();
	compareEdit(edit_fields, {"expiryDate", "daterange"});

	const auto remove_field = [&](const QString &field) {
		return QStringList{"column.remove"} + invoice_table + QStringList{"--column", field};
	};
	const auto blocked_removal = invoke(remove_field("inv_") + QStringList{"--preview"});
	QCOMPARE(blocked_removal.exit_code, 7);
	compareEdit(remove_field("startDay"), {"startDay"});
	compareEdit(remove_field("endDay"), {"endDay"});

	const QStringList edit_diagram {"--diagram", path};
	compareEdit(QStringList{"external.create"} + edit_diagram +
				QStringList{"--schema", "public", "--name", "externalCode", "--mnemonic", "exc", "--kind", "enum",
							"--path", "ext", "--description", "External lookup"},
				{"ext_externalCode_e", "extexc_", "External lookup"});
	compareEdit(QStringList{"external.update"} + edit_diagram +
				QStringList{"--table", "public.\"ext_externalCode_e\"", "--description", "External code revised"},
				{"External code revised"});
	compareEdit(QStringList{"external.remove"} + edit_diagram +
				QStringList{"--table", "public.\"ext_externalCode_e\""}, {"ext_externalCode_e"});

	const auto source_path = tmp_dir.filePath("external-source.dbm");
	const auto new_source_path = tmp_dir.filePath("new-external-source.dbm");
	QVERIFY(QFile::copy(path, source_path));
	QVERIFY(QFile::copy(path, new_source_path));
	compareEdit(QStringList{"schema.create"} + edit_diagram + QStringList{"--schema", "cli_external"}, {"cli_external"});
	compareEdit(QStringList{"external.import"} + edit_diagram +
				QStringList{"--schema", "cli_external", "--source-dbm", source_path, "--source-table", "public.partner"},
				{"cli_external.partner"});
	const QStringList partner_table {"--table", "cli_external.partner"};
	compareEdit(QStringList{"external.update"} + edit_diagram + partner_table +
				QStringList{"--source-dbm", new_source_path, "--source-table", "public.partner", "--description", "Relinked"},
				{"Relinked", "new-external-source.dbm", "public.partner"});
	compareEdit(QStringList{"external.remove"} + edit_diagram + partner_table, {"cli_external.partner"});
	const QStringList create_module = QStringList{"module.create"} + edit_diagram + QStringList{"--schema", "public"};
	const QStringList inspect_diagram = QStringList{"diagram.inspect"} + edit_diagram;
	const auto before_invalid_geometry = invoke(inspect_diagram);
	QVERIFY2(before_invalid_geometry.exit_code == 0, before_invalid_geometry.output.constData());
	const QList<QStringList> invalid_geometry {
		{"--x", "80"}, {"--height", "240"}, {"--x", "wrong", "--y", "80"},
		{"--x", "nan", "--y", "80"}, {"--x", "80", "--y", "inf"},
		{"--width", "320", "--height", "0"}, {"--width", "-1", "--height", "240"}
	};
	for(const auto &flags : invalid_geometry)
		QCOMPARE(invoke(create_module + QStringList{"--kind", "namespace", "--name", "invalidGeometry",
													"--mnemonic", "ige", "--preview"} + flags).exit_code, 2);
	const auto after_invalid_geometry = invoke(inspect_diagram);
	QCOMPARE(after_invalid_geometry.json.value("diagram"), before_invalid_geometry.json.value("diagram"));
	QCOMPARE(after_invalid_geometry.json.value("data"), before_invalid_geometry.json.value("data"));
	compareEdit(create_module + QStringList{"--kind", "namespace", "--name", "sampleRoot", "--mnemonic", "smr",
										   "--x", "400", "--y", "240"},
				{"sampleRoot_m", "smr_"}, {{"x", 400}, {"y", 240}});
	compareEdit(create_module + QStringList{"--kind", "dictionary", "--name", "category", "--mnemonic", "cat",
										   "--parent", "public.\"sampleRoot_m\"", "--description", "Example catalog",
										   "--width", "700", "--height", "600"},
				{"smr_category_d", "smrcat_", "smrcat_ordinal_au", "Example catalog"}, {{"width", 700}, {"height", 600}});

	const auto link_spec_file = tmp_dir.filePath("new-module-link.json");
	QFile link_spec(link_spec_file);
	QVERIFY(link_spec.open(QIODevice::WriteOnly));
	QVERIFY(link_spec.write(R"JSON({"relationship": {"kind": "ownership", "newModuleEnd": "to",
		"relatedTable": "public.invoice", "role": "booking", "mandatory": true}})JSON") > 0);
	link_spec.close();
	compareEdit(create_module + QStringList{"--kind", "register", "--name", "payment", "--mnemonic", "pay",
										   "--spec-json", link_spec_file, "--x", "640", "--y", "240"},
				{"inv_payment_r", "invpay_", "booking"}, {{"x", 640}, {"y", 240}});

	QVERIFY(link_spec.open(QIODevice::WriteOnly | QIODevice::Truncate));
	QVERIFY(link_spec.write(R"JSON({"relationship": {"kind": "reference", "newModuleEnd": "from",
		"relatedTable": "public.partner"}})JSON") > 0);
	link_spec.close();
	compareEdit(create_module + QStringList{"--kind", "business", "--name", "requester", "--mnemonic", "req",
										   "--spec-json", link_spec_file, "--x", "320", "--y", "80",
										   "--width", "700", "--height", "600"},
				{"requester", "req_", "req_par"}, {{"x", 320}, {"y", 80}, {"width", 700}, {"height", 600}});

	QVERIFY(link_spec.open(QIODevice::WriteOnly | QIODevice::Truncate));
	QVERIFY(link_spec.write(R"JSON({"relationship": {"kind": "descriptive", "newModuleEnd": "from",
		"relatedTable": "public.partner"}})JSON") > 0);
	link_spec.close();
	const QStringList invalid_create = create_module + QStringList{"--kind", "business", "--name", "rejected",
																	 "--mnemonic", "rej", "--spec-json", link_spec_file,
																	 "--x", "160", "--y", "80", "--width", "700", "--height", "600"};
	const auto rejected_preview = invoke(invalid_create + QStringList{"--preview"});
	QCOMPARE(rejected_preview.exit_code, 7);
	const auto rejected_create = invoke(invalid_create + preconditions(rejected_preview.json));
	QCOMPARE(rejected_create.exit_code, 7);
	QCOMPARE(rejected_create.json.value("diagram"), rejected_preview.json.value("diagram"));
	const auto no_rejected_module = invoke(QStringList{"diagram.inspect"} + edit_diagram +
										   QStringList{"--table", "public.rejected"});
	QCOMPARE(no_rejected_module.exit_code, 4);

	const auto before_undo = invoke(QStringList{"diagram.inspect"} + edit_diagram);
	const QStringList undo = QStringList{"diagram.undo"} + edit_diagram;
	const QStringList redo = QStringList{"diagram.redo"} + edit_diagram;
	const auto undo_preview = invoke(undo + QStringList{"--preview"});
	QVERIFY2(undo_preview.exit_code == 0, undo_preview.output.constData());
	QCOMPARE(undo_preview.json.value("diagram"), before_undo.json.value("diagram"));
	QCOMPARE(undo_preview.json.value("data").toObject().value("basis"), QJsonValue("history"));
	QVERIFY(undo_preview.output.contains("requester"));
	const auto undone = invoke(undo + preconditions(undo_preview.json));
	QVERIFY2(undone.exit_code == 0, undone.output.constData());
	QCOMPARE(undone.json.value("changes"), undo_preview.json.value("changes"));
	QCOMPARE(invoke(QStringList{"diagram.inspect"} + edit_diagram +
					QStringList{"--table", "public.requester"}).exit_code, 4);
	QCOMPARE(invoke(redo + preconditions(before_undo.json)).exit_code, 6);
	compareEdit(redo, {"requester"});
	const auto restored = invoke(inspect_diagram + QStringList{"--table", "public.requester"});
	QVERIFY2(restored.exit_code == 0, restored.output.constData());
	const auto geometry_saved = invoke(QStringList{"diagram.save"} + edit_diagram + preconditions(restored.json));
	QVERIFY2(geometry_saved.exit_code == 0, geometry_saved.output.constData());
	DatabaseModel reopened;
	reopened.createSystemObjects(false);
	reopened.loadModel(path);
	auto *requester = reopened.getTable("public.requester");
	QVERIFY(requester);
	QCOMPARE(requester->getPosition(), QPointF(320, 80));
	QCOMPARE(requester->getDiagramLayout().table_size, QSizeF(700, 600));
	QVERIFY(requester->getColumn("par_"));
	const QStringList requester_table {"--table", "public.requester"};
	const QStringList inspect_requester = QStringList{"diagram.inspect"} + edit_diagram + requester_table;
	const auto automatic = invoke(inspect_requester);
	QVERIFY2(automatic.exit_code == 0, automatic.output.constData());
	const auto automatic_table = automatic.json.value("data").toObject().value("tables").toArray().at(0).toObject();
	const auto automatic_geometry = automatic_table.value("geometry").toObject();
	QVERIFY(automatic_geometry.value("x").isDouble());
	QVERIFY(automatic_geometry.value("y").isDouble());
	QVERIFY(automatic_geometry.value("width").toDouble() > 0);
	QVERIFY(automatic_geometry.value("height").toDouble() > 0);

	compareEdit(QStringList{"layout.place"} + edit_diagram + requester_table +
				QStringList{"--x", "480", "--y", "160"}, {"public.requester", "480", "160"});
	compareEdit(QStringList{"layout.resize"} + edit_diagram + requester_table +
				QStringList{"--width", "260", "--height", "220"}, {"size", "260", "220"});
	const auto resized = invoke(inspect_requester);
	QVERIFY2(resized.exit_code == 0, resized.output.constData());
	const auto resized_table = resized.json.value("data").toObject().value("tables").toArray().at(0).toObject();
	const QJsonObject expected_geometry{{"x", 480}, {"y", 160}, {"width", 260}, {"height", 220}};
	QCOMPARE(resized_table.value("geometry"), QJsonValue(expected_geometry));
	QCOMPARE(resized_table.value("columns"), automatic_table.value("columns"));

	const auto full_inspection = invoke(QStringList{"diagram.inspect"} + edit_diagram);
	QVERIFY2(full_inspection.exit_code == 0, full_inspection.output.constData());
	const auto tables = full_inspection.json.value("data").toObject().value("tables").toArray();
	const auto matching_table = std::find_if(tables.cbegin(), tables.cend(), [](const auto &entry) {
		return entry.toObject().value("name").toString() == "public.requester";
	});
	QVERIFY(matching_table != tables.cend());
	QCOMPARE((*matching_table).toObject(), resized_table);
	QCOMPARE(full_inspection.json.value("diagram"), resized.json.value("diagram"));
	QCOMPARE(invoke(QStringList{"layout.resize"} + edit_diagram + requester_table +
					QStringList{"--width", "-1", "--height", "220", "--preview"}).exit_code, 2);

	const auto route_file = tmp_dir.filePath("layout-route.json");
	QFile route_spec(route_file);
	QVERIFY(route_spec.open(QIODevice::WriteOnly));
	QVERIFY(route_spec.write(R"JSON({"points": [{"x":480,"y":220}, {"x":350,"y":220},
												  {"x":350,"y":50}, {"x":150,"y":50}]})JSON") > 0);
	route_spec.close();
	const QStringList fk_selector {"--fk-table", "public.requester", "--fk-constraint", "req_par_"};
	compareEdit(QStringList{"layout.route"} + edit_diagram + fk_selector + QStringList{"--spec-json", route_file},
				{"req_par_", "anchors"});
	compareEdit(QStringList{"layout.reset-route"} + edit_diagram + fk_selector, {"req_par_", "anchors"});
	const QStringList membership_selector {"--parent", "public.\"sampleRoot_m\"", "--child", "public.smr_category_d"};
	compareEdit(QStringList{"layout.route"} + edit_diagram + membership_selector + QStringList{"--spec-json", route_file},
				{"smr_category_d", "anchors"});
	compareEdit(QStringList{"layout.reset-route"} + edit_diagram + membership_selector, {"smr_category_d", "anchors"});

	QVERIFY(link_spec.open(QIODevice::WriteOnly | QIODevice::Truncate));
	QVERIFY(link_spec.write(R"JSON({"relationship": {"kind": "descriptive", "newModuleEnd": "to",
		"relatedTable": "public.invoice"}})JSON") > 0);
	link_spec.close();
	compareEdit(create_module + QStringList{"--kind", "dictionary", "--name", "criterion", "--mnemonic", "crt",
										   "--spec-json", link_spec_file}, {"inv_criterion_d"});
	const QStringList fold = QStringList{"layout.fold"} + edit_diagram + QStringList{"--table", "public.inv_criterion_d"};
	compareEdit(fold + QStringList{"--folded", "true"}, {"catalog-folded"});
	compareEdit(fold + QStringList{"--folded", "false"}, {"catalog-folded"});
}
catch(Exception &error)
{
	QFAIL(qPrintable(error.getExceptionsText()));
}

QString CliTest::fixtureFile(const QString &name)
{
	return QString("%1/fixtures/%2").arg(CLI_TEST_DIR, name);
}

bool CliTest::fixModel(const QString &input, const QString &out_name, QString &output)
{
	output = tmp_dir.filePath(out_name);
	QProcess cli;
	QProcessEnvironment env = QProcessEnvironment::systemEnvironment();

	/* The executable is run straight from the build tree, so it needs to find the libraries
	 * that were built alongside it */
	#if defined(Q_OS_WIN)
		static const QString LibPathVar { "PATH" };
	#elif defined(Q_OS_MACOS)
		static const QString LibPathVar { "DYLD_LIBRARY_PATH" };
	#else
		static const QString LibPathVar { "LD_LIBRARY_PATH" };
	#endif

	env.insert(LibPathVar, QString(CLI_LIBS_PATH) + QDir::listSeparator() + env.value(LibPathVar));
	env.insert("QT_QPA_PLATFORM", "offscreen");
	env.insert(GlobalAttributes::EnvTmpPath, tmp_dir.path());

	cli.setProcessEnvironment(env);
	cli.start(CLI_BIN, { "--fix-model", "--input", input, "--output", output });

	if(!cli.waitForFinished(120000))
		qFatal("The pgmodeler-cli process did not finish: %s", qPrintable(cli.errorString()));

	QString out = QString::fromUtf8(cli.readAllStandardOutput() + cli.readAllStandardError());

	// Builds with the license check can't run the CLI unless the license was validated by the user
	if(out.contains("license", Qt::CaseInsensitive) && !QFile::exists(output))
		return false;

	if(cli.exitCode() != 0 || !QFile::exists(output))
		qFatal("The model fix failed:\n%s", qPrintable(out));

	return true;
}

QMap<QString, QString> CliTest::headerAttributes(const QString &filename)
{
	QMap<QString, QString> attrs;
	QFile file(filename);

	if(!file.open(QIODevice::ReadOnly))
		return attrs;

	QString xml = QString::fromUtf8(file.readAll());
	QRegularExpressionMatch tag = QRegularExpression("<dbmodel(.*?)>", QRegularExpression::DotMatchesEverythingOption).match(xml);
	QRegularExpressionMatchIterator itr = QRegularExpression("([\\w-]+)=\"([^\"]*)\"").globalMatch(tag.captured(1));

	while(itr.hasNext())
	{
		QRegularExpressionMatch attr = itr.next();
		attrs[attr.captured(1)] = attr.captured(2);
	}

	return attrs;
}

QStringList CliTest::sceneRects(const QString &filename)
{
	QStringList rects;
	QFile file(filename);

	if(!file.open(QIODevice::ReadOnly))
		return rects;

	QRegularExpressionMatchIterator itr = QRegularExpression("<scene [^>]*>").globalMatch(QString::fromUtf8(file.readAll()));

	while(itr.hasNext())
		rects.append(itr.next().captured(0));

	return rects;
}

QMap<QString, QString> CliTest::objectScenes(const QString &filename)
{
	QMap<QString, QString> scenes;
	QFile file(filename);

	if(!file.open(QIODevice::ReadOnly))
		return scenes;

	QRegularExpressionMatchIterator itr = QRegularExpression("^<(table|view|foreigntable|textbox) ([^>]*)>",
																													 QRegularExpression::MultilineOption).globalMatch(QString::fromUtf8(file.readAll()));

	while(itr.hasNext())
	{
		QString attrs = itr.next().captured(2);
		QRegularExpressionMatch name = QRegularExpression("name=\"([^\"]*)\"").match(attrs),
				scene = QRegularExpression("(?<![\\w-])scene=\"([^\"]*)\"").match(attrs);

		scenes[name.captured(1)] = scene.captured(1);
	}

	return scenes;
}

QStringList CliTest::objectNames(const QString &filename)
{
	QStringList names;
	QFile file(filename);

	if(!file.open(QIODevice::ReadOnly))
		return names;

	QRegularExpressionMatchIterator itr = QRegularExpression("^<(\\w+) name=\"([^\"]*)\"",
																													 QRegularExpression::MultilineOption).globalMatch(QString::fromUtf8(file.readAll()));

	while(itr.hasNext())
	{
		QRegularExpressionMatch match = itr.next();

		if(match.captured(1) != "relationship")
			names.append(match.captured(1) + ":" + match.captured(2));
	}

	names.sort();
	return names;
}

void CliTest::fixedModelKeepsSchemaSegmentation()
{
	QString input = fixtureFile("segmented_by_schema.dbm");
	FIX_MODEL(fixed, input, "schema_fixed.dbm");
	QMap<QString, QString> in_attrs = headerAttributes(input),
			out_attrs = headerAttributes(fixed);

	QCOMPARE(in_attrs["seg-mode"], QString("1"));

	for(auto &attr : { "seg-mode", "seg-threshold", "last-scene", "scene-rect" })
		QCOMPARE(out_attrs[attr], in_attrs[attr]);

	QVERIFY(!sceneRects(input).isEmpty());
	QCOMPARE(sceneRects(fixed), sceneRects(input));
	QCOMPARE(objectScenes(fixed), objectScenes(input));
}

void CliTest::fixedModelKeepsThresholdSegmentation()
{
	QString input = fixtureFile("segmented_by_threshold.dbm");
	FIX_MODEL(fixed, input, "threshold_fixed.dbm");
	QMap<QString, QString> in_attrs = headerAttributes(input),
			out_attrs = headerAttributes(fixed);

	QCOMPARE(in_attrs["seg-mode"], QString("2"));

	// seg-obj-count isn't copied, it's recomputed from the recreated objects, which must match the input's
	for(auto &attr : { "seg-mode", "seg-threshold", "seg-obj-count", "last-scene", "scene-rect" })
		QCOMPARE(out_attrs[attr], in_attrs[attr]);

	QCOMPARE(sceneRects(fixed), sceneRects(input));
	QCOMPARE(objectScenes(fixed), objectScenes(input));
}

void CliTest::fixedModelKeepsOtherHeaderAttributes()
{
	QString input = fixtureFile("segmented_by_schema.dbm");
	FIX_MODEL(fixed, input, "header_fixed.dbm");
	QMap<QString, QString> in_attrs = headerAttributes(input),
			out_attrs = headerAttributes(fixed);

	// The fixture uses values different from the model's defaults for all of these
	QCOMPARE(in_attrs["author"], QString("Test &amp; Co"));

	for(auto &attr : { "author", "default-schema", "default-owner", "last-position", "last-zoom",
										 "show-sys-schemas-rects", "gen-disabled-objs-code", "layer-name-colors",
										 "layer-rect-colors", "show-layer-names", "show-layer-rects", "layers", "active-layers" })
	{
		QVERIFY2(out_attrs.contains(attr), attr);
		QCOMPARE(out_attrs[attr], in_attrs[attr]);
	}
}

void CliTest::fixedModelKeepsTheHideRelationshipsOption()
{
	// The option is only written to the file when enabled, so a model that doesn't use it must stay without the attribute
	QString plain_input = fixtureFile("segmented_by_schema.dbm");
	FIX_MODEL(plain_fixed, plain_input, "plain_fixed.dbm");

	QVERIFY(!headerAttributes(plain_fixed).contains("hide-rels"));

	QFile file(plain_input);
	QVERIFY(file.open(QIODevice::ReadOnly));

	QString xml = QString::fromUtf8(file.readAll());
	file.close();

	QVERIFY(xml.contains(" seg-mode=\"1\""));
	xml.replace(" seg-mode=\"1\"", " seg-mode=\"1\" hide-rels=\"true\"");

	QString hide_input = tmp_dir.filePath("hide_rels.dbm");
	QFile out_file(hide_input);

	QVERIFY(out_file.open(QIODevice::WriteOnly));
	out_file.write(xml.toUtf8());
	out_file.close();

	FIX_MODEL(hide_fixed, hide_input, "hide_fixed.dbm");

	QCOMPARE(headerAttributes(hide_fixed)["hide-rels"], QString("true"));
}

void CliTest::fixingModelWithoutSegmentationKeepsItUnsegmented()
{
	// A model created before the segmentation modes existed
	FIX_MODEL(fixed, QString("%1/demo.dbm").arg(SAMPLESDIR), "demo_fixed.dbm");
	QMap<QString, QString> attrs = headerAttributes(fixed);

	QCOMPARE(attrs["seg-mode"], QString("0"));
	QVERIFY(sceneRects(fixed).isEmpty());

	for(auto &scene : objectScenes(fixed))
		QVERIFY(scene.isEmpty());
}

void CliTest::objectsAfterIdCommentsAreNotDiscarded()
{
	// Each object of a split model's file starts with an <!-- ID --> line, which joined in a single model look like this
	QFile file(QString("%1/northwind.dbm").arg(SAMPLESDIR));
	QStringList lines;
	int id = 1;

	QVERIFY(file.open(QIODevice::ReadOnly));
	lines = QString::fromUtf8(file.readAll()).split('\n');
	file.close();

	// Inserting the comment before each root level opening tag that follows the <dbmodel> tag
	QStringList result;
	bool in_dbmodel_tag = false, past_dbmodel_tag = false;
	static QRegularExpression root_tag_rx("^<[a-z]+[ >]");

	for(auto &line : lines)
	{
		if(past_dbmodel_tag && root_tag_rx.match(line).hasMatch())
			result.append(QString("<!-- %1 -->").arg(id++));

		result.append(line);

		// The <dbmodel> tag spans a few lines and ends in the first one that closes it
		if(!past_dbmodel_tag)
		{
			in_dbmodel_tag = in_dbmodel_tag || line.startsWith("<dbmodel");
			past_dbmodel_tag = in_dbmodel_tag && line.trimmed().endsWith(">");
		}
	}

	QVERIFY2(id > 10, "the model must have enough objects to make the test meaningful");

	QString with_ids = tmp_dir.filePath("northwind_ids.dbm");
	QFile out(with_ids);

	QVERIFY(out.open(QIODevice::WriteOnly));
	out.write(result.join('\n').toUtf8());
	out.close();

	FIX_MODEL(fixed_plain, QString("%1/northwind.dbm").arg(SAMPLESDIR), "northwind_plain_fixed.dbm");
	FIX_MODEL(fixed_ids, with_ids, "northwind_ids_fixed.dbm");

	QStringList expected = objectNames(fixed_plain);

	QVERIFY(expected.size() > 10);
	QCOMPARE(objectNames(fixed_ids), expected);
}

QTEST_MAIN(CliTest)
#include "clitest.moc"

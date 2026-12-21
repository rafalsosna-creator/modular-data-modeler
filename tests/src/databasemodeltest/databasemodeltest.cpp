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
#include "databasemodel.h"
#include "mdmchangeregister.h"
#include <QTemporaryDir>
#include "table.h"
#include "pgmodelerunittest.h"

class DatabaseModelTest: public QObject, public PgModelerUnitTest {
	Q_OBJECT

	public:
		DatabaseModelTest() : PgModelerUnitTest(SCHEMASDIR){}

	private slots:
		void saveObjectsMetadata();
		void loadObjectsMetadata();
		void saveSplitSQLDefinition();
		void getObjectIndexTreatsRemovedObjectsAsOutsideTheModel();
		void migrationRegisterPersistsIntentAndRestoresTables();
		void migrationRegisterRecognizesDraftFilenames();
};

void DatabaseModelTest::saveObjectsMetadata()
{
	DatabaseModel dbmodel;
	QTextStream out(stdout);
	QString output=QFileInfo(BINDIR).absolutePath() + GlobalAttributes::DirSeparator + QString("demo.omf"),
			input=SAMPLESDIR + GlobalAttributes::DirSeparator + QString("demo.dbm");

	try
	{
		QDir dir;
		dir.remove(output);
		dbmodel.createSystemObjects(false);
		dbmodel.loadModel(input);
		dbmodel.saveObjectsMetadata(output);
	}
	catch (Exception &e)
	{
		out << e.getExceptionsText() << Qt::endl;
	}

	QCOMPARE(QFileInfo(output).exists(), true);
}

void DatabaseModelTest::loadObjectsMetadata()
{
	DatabaseModel dbmodel;
	QTextStream out(stdout);
	QString input_opf=QFileInfo(BINDIR).absolutePath() + GlobalAttributes::DirSeparator + QString("demo.omf"),
			input_dbm=SAMPLESDIR + GlobalAttributes::DirSeparator + QString("demo.dbm"),
			output=QFileInfo(BINDIR).absolutePath() + GlobalAttributes::DirSeparator + QString("demo_changed.dbm");

	try
	{
		dbmodel.createSystemObjects(false);
		dbmodel.loadModel(input_dbm);
		dbmodel.loadObjectsMetadata(input_opf);
		dbmodel.saveModel(output, SchemaParser::XmlCode);
		QCOMPARE(true, true);
	}
	catch (Exception &e)
	{
		out << e.getExceptionsText() << Qt::endl;
		QCOMPARE(false, true);
	}
}

void DatabaseModelTest::saveSplitSQLDefinition()
{
	DatabaseModel dbmodel;
	QTextStream out(stdout);
	QString output=QFileInfo(BINDIR).absolutePath() + GlobalAttributes::DirSeparator + "demo_split_test",
			input_dbm=SAMPLESDIR + GlobalAttributes::DirSeparator + QString("demo.dbm");

	try
	{
		QDir dir(output);
		dir.removeRecursively();
		dbmodel.createSystemObjects(false);
		dbmodel.loadModel(input_dbm);
		dbmodel.saveSplitSQLDefinition(output);
		QCOMPARE(true, true);
	}
	catch (Exception &e)
	{
		out << e.getExceptionsText() << Qt::endl;
		QCOMPARE(false, true);
	}
}

void DatabaseModelTest::getObjectIndexTreatsRemovedObjectsAsOutsideTheModel()
{
	try
	{
		DatabaseModel model;
		Table *table = new Table;

		model.createSystemObjects(true);
		table->setName("tab");
		table->setSchema(model.getObject("public", ObjectType::Schema));
		model.addTable(table);
		QCOMPARE(model.getObjectIndex(table), 0);

		//Removed but still allocated (what the operation list's pool holds)
		model.removeTable(table);
		QCOMPARE(model.getObjectIndex(table), -1);

		//Put back (undo of a removal)
		model.addTable(table);
		QCOMPARE(model.getObjectIndex(table), 0);

		/* Removed and then deleted: the pointer dangles but must still be reported as outside
		 * the model without being dereferenced */
		model.removeTable(table);
		BaseObject *dangling = table;
		delete table;
		QCOMPARE(model.getObjectIndex(dangling), -1);
	}
	catch(Exception &e)
	{
		QFAIL(e.getExceptionsText().toStdString().c_str());
	}
}

void DatabaseModelTest::migrationRegisterRecognizesDraftFilenames()
{
	for(const auto *filename : {"database/model/agn.changes.dbm", "AGN.CHANGES.DBM", "changes.dbm"})
	{
		DatabaseModel model;
		model.getChangeRegister().enable(filename);
		QVERIFY(model.getChangeRegister().isEnabled());
	}

	for(const auto *filename : {"agn.current.dbm", ".changes.dbm", "changes-000000000017.dbm", "agn.changes.dbm.bak"})
	{
		DatabaseModel model;
		model.getChangeRegister().enable(filename);
		QVERIFY(!model.getChangeRegister().isEnabled());
	}
}

void DatabaseModelTest::migrationRegisterPersistsIntentAndRestoresTables()
{
	QTemporaryDir directory;
	QVERIFY(directory.isValid());
	const auto filename = directory.filePath("model.changes.dbm");
	const auto archive = directory.filePath("changes-000000000017.dbm");

	const auto add_column = [](Table *table, const QString &name, const QString &type) {
		auto *column = new Column;
		column->setName(name);
		column->setType(PgSqlType::parseString(type));
		table->addColumn(column);
		return column;
	};
	const auto add_table = [](DatabaseModel &model, const QString &name) {
		auto *table = new Table;
		table->setName(name);
		table->setSchema(model.getSchema("public"));
		model.addTable(table);
		return table;
	};
	const auto ids = [](Mdm::ChangeRegister &reg, const QString &kind, bool inactive = false) {
		QStringList result;
		for(const auto &entry : reg.entries(inactive))
			if(entry.kind == kind)
				result.append(entry.id);
		return result;
	};

	try
	{
		DatabaseModel model;
		model.createSystemObjects(true);
		auto *table = add_table(model, "invoice");
		auto *first = add_column(table, "label", "varchar(32)");
		auto *second = add_column(table, "amount", "integer");
		model.saveModel(filename, SchemaParser::XmlCode);
		auto &reg = model.getChangeRegister();
		QVERIFY(reg.isEnabled());

		table->setName("invoiceDraft");
		first->setName("title");
		add_column(table, "tail", "text");
		table->removeObject(second);
		delete second;
		auto *replaced = add_column(table, "amount", "numeric(10,2)");
		replaced->setNotNull(true);
		auto *unique = new Constraint;
		unique->setName("inv_title_u");
		unique->setConstraintType(ConstraintType::Unique);
		unique->addColumn(first, Constraint::SourceCols);
		table->addConstraint(unique);

		QVERIFY(reg.refresh(true));
		QCOMPARE(table->getColumn(1u)->getName(), QString("amount"));
		QCOMPARE(table->getColumn(2u)->getName(), QString("tail"));
		QVERIFY(ids(reg, "delete-column").isEmpty());
		QCOMPARE(ids(reg, "add-column").size(), 1);
		QCOMPARE(ids(reg, "add-constraint").size(), 1);
		QCOMPARE(ids(reg, "change-not-null").size(), 1);
		QCOMPARE(ids(reg, "change-type").size(), 1);
		const auto type = ids(reg, "change-type").front();
		const QString note = "Convert existing amounts.\n-- Keep SQL comment text.";
		reg.setInstruction(type, note);
		const auto instruction = reg.addInstruction("Normalize old records first.");
		reg.move(instruction, reg.entries(false).front().id);
		QCOMPARE(reg.entries(false).front().id, instruction);

		model.removeTable(table);
		reg.refresh();
		const auto deletion = ids(reg, "delete-table").value(0);
		QVERIFY(!deletion.isEmpty());
		QVERIFY(ids(reg, "change-type").isEmpty());
		QCOMPARE(ids(reg, "change-type", true).front(), type);
		auto *replacement = add_table(model, "invoiceDraft");
		add_column(replacement, "other", "integer");
		reg.refresh();
		QCOMPARE(ids(reg, "add-table").size(), 1);
		model.saveModel(archive, SchemaParser::XmlCode);

		DatabaseModel reopened;
		reopened.createSystemObjects(false);
		reopened.loadModel(archive);
		auto &saved = reopened.getChangeRegister();
		saved.refresh();
		QCOMPARE(saved.entries(false).front().id, instruction);
		QCOMPARE(ids(saved, "delete-table").value(0), deletion);
		try
		{
			saved.restoreTable(deletion);
			QFAIL("Restoring a table must detect an occupied name.");
		}
		catch(Exception &error)
		{
			QCOMPARE(error.getErrorCode(), ErrorCode::AsgDuplicatedObject);
		}
		auto *other = reopened.getTable("public.invoiceDraft");
		QVERIFY(other);
		reopened.removeTable(other);
		saved.refresh();
		QVERIFY(ids(saved, "add-table").isEmpty());
		auto *restored = saved.restoreTable(deletion);
		QVERIFY(restored);
		QCOMPARE(restored->getColumn(0u)->getName(), QString("title"));
		QCOMPARE(restored->getColumn(1u)->getName(), QString("amount"));
		QVERIFY(restored->getConstraint("inv_title_u"));
		QVERIFY(ids(saved, "delete-table").isEmpty());
		QCOMPARE(ids(saved, "change-type").value(0), type);
		for(const auto &entry : saved.entries(false))
			if(entry.id == type)
				QCOMPARE(entry.instruction, note);

		auto *restored_amount = restored->getColumn("amount");
		restored_amount->setType(PgSqlType("integer"));
		restored_amount->setNotNull(false);
		saved.refresh();
		QVERIFY(ids(saved, "change-type").isEmpty());
		QCOMPARE(ids(saved, "change-type", true).value(0), type);
		restored_amount->setType(PgSqlType::parseString("numeric(12,2)"));
		saved.refresh();
		QCOMPARE(ids(saved, "change-type").value(0), type);
		saved.clear();
		QVERIFY(saved.entries(true).isEmpty());
		QVERIFY(saved.save().isEmpty());
	}
	catch(Exception &error)
	{
		QFAIL(qPrintable(error.getExceptionsText()));
	}
}

QTEST_MAIN(DatabaseModelTest)
#include "databasemodeltest.moc"

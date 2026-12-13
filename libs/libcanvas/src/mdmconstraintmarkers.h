/* Modular Data Modeling support for pgModeler. Licensed under GPL-3.0. */
#ifndef MDMCONSTRAINTMARKERS_H
#define MDMCONSTRAINTMARKERS_H

#include <QGraphicsItem>
#include <QColor>
#include <vector>

class Constraint;

class MdmConstraintMarkers : public QGraphicsItem
{
public:
	struct Marker
	{
		Constraint *constraint;
		int number;
		QRectF badge;
		QRectF row;
		QColor ink;
		QString name, kind, preset;
	};

	explicit MdmConstraintMarkers(QGraphicsItem *parent, bool on_canvas = false);
	static QFont textFont();
	static double kindWidth();
	static double diameter(int largest);
	static double spacing();
	void setMarkers(std::vector<Marker> items);
	Constraint *constraintAt(const QPointF &scene_position) const;
	QRectF boundingRect() const override;
	void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override;

private:
	std::vector<Marker> markers;
	QRectF bounds;
	bool on_canvas;
};

#endif

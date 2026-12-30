#pragma once

#include "model/Mapping.h"
#include <QWidget>

class QCheckBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QScrollArea;

class AksharaGrid : public QWidget
{
    Q_OBJECT
public:
    explicit AksharaGrid(QWidget *parent = nullptr);
    void setMapping(const varnamala::Mapping &mapping);
    void setSelected(int index);
    void setEditing(bool enabled);
    void setIastVisible(bool visible);
    bool iastVisible() const;
    static QFont scriptFont(int points);

signals:
    void activated(int index);
    void addRequested();
    void moveRequested(int direction);
    void removeRequested();

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void arrange();
    void moveFocus(int index, int key);

    QWidget *actions;
    QPushButton *earlier;
    QPushButton *later;
    QPushButton *remove;
    QVector<bool> assigned;
    QScrollArea *area;
    QWidget *content;
    QGridLayout *grid;
    QCheckBox *iast;
    QLabel *empty;
    QLabel *warning;
    QVector<QLabel *> headers;
    QVector<QPushButton *> keys;
    QVector<QLabel *> captions;
    QVector<varnamala::Group> groups;
    QVector<QVector<int>> rows;
    int columns = 0;
};

#pragma once

#include "app/MappingDocument.h"
#include <QMainWindow>
#include <QSettings>

class AksharaGrid;
class PlaybackPanel;
class VideoSegmentPlayer;
class QSplitter;
class QScrollArea;
class QStackedWidget;
class QLabel;

class PlayerWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit PlayerWindow(QWidget *parent = nullptr);
    void openFile(const QString &video);
    void openMapping(const QString &path);
    void restoreLastFile();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    enum class Load { Idle, Opening, Restoring };
    void createMenus();
    QWidget *createWelcome();
    QString chooseVideo();
    void beginLoad(const QString &error);
    void checkLoad();
    void failed(const QString &error);
    void updateWindow();
    enum class Mode { Learn, Check, Edit };
    void switchMode(Mode next);
    void showMode(Mode next);
    void refreshSelection();
    void addEntry();
    void moveEntry(int direction);
    void removeEntry();
    bool replaceEntries(const QVector<varnamala::Akshara> &entries, int selection);
    bool applyDraft();
    bool confirmDraft();
    void select(int index);
    void restoreLayout();
    bool save(bool choosePath);
    bool confirmChanges();

    QSettings settings;
    varnamala::MappingDocument document;
    Load load = Load::Idle;
    bool available = false;
    int selected = -1;
    QString lastFile;
    QString message;
    QSplitter *columns;
    QSplitter *left;
    QStackedWidget *screen;
    VideoSegmentPlayer *player;
    QScrollArea *controls;
    PlaybackPanel *panel;
    AksharaGrid *grid;
    QLabel *subtitle;
    QWidget *choices;
    QAction *open;
    QAction *create;
    QAction *saveFile;
    QAction *saveAs;
    QAction *practice;
    QAction *edit;
    Mode mode = Mode::Learn;
    QByteArray normalLayout;
    QByteArray editLayout;
};

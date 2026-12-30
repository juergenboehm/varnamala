#include "PlayerWindow.h"
#include "AksharaGrid.h"
#include "PlaybackPanel.h"
#include "TimeEditor.h"
#include "player/VideoSegmentPlayer.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

namespace {
const auto windowStyle = R"(
    QWidget#welcome { background: #142f39; }
    #welcome QLabel { color: #eef6f4; }
    #welcome QLabel#title { color: #f3cb8a; }
    #welcome QPushButton { background: #244652; color: white; border: 1px solid #6f929a;
                           border-radius: 6px; padding: 9px 16px; }
    #welcome QPushButton#open { background: #eef6f4; color: #143841; }
    #welcome QPushButton:hover, #welcome QPushButton:focus { border-color: #efbd6a; }
    #aksharas, #letters, #playback { background: #f6f8f8; }
    #aksharas QLabel, #playback QLabel, #aksharas QCheckBox, #playback QCheckBox { color: #183541; }
    #playback QLabel:disabled, #playback QCheckBox:disabled { color: #718187; }
    #letters QLabel#group { padding: 10px 0 2px 2px; color: #46636d; font-weight: bold; }
    QLabel#gridTitle, QLabel#selection { font-size: 13pt; font-weight: bold; }
    QPushButton#letter { background: white; border: 2px solid #dde5e6; border-radius: 8px; }
    QPushButton#letter:hover { background: #e2f2ef; border-color: #639c98; }
    QPushButton#letter:checked, QPushButton#play:enabled { background: #116961; border-color: #116961; color: white; }
    #playback QLabel#draftState { color: #88511d; font-weight: bold; }
    QPushButton#apply:enabled, QPushButton#addEntry:enabled {
        background: #116961; color: white; border-radius: 5px; padding: 6px 9px;
        border: 2px solid #116961;
    }
    QPushButton#apply:focus, QPushButton#addEntry:focus { border-color: #d78c31; }
    QPushButton#letter:disabled { background: #edf1f1; }
    QPushButton#play, QPushButton#restart { border-radius: 6px; padding: 8px 12px;
        background: #e6edee; color: #193941; border: 2px solid #d5e0e1; }
    QPushButton#play:disabled, QPushButton#restart:disabled { color: #73878a; }
    QPushButton#play:hover, QPushButton#restart:hover { border-color: #56afa8; }
    QPushButton#letter:focus, QPushButton#play:focus, QPushButton#restart:focus { border-color: #d78c31; }
)";

const QString jsonFilter = QStringLiteral("Zuordnungen (*.json);;Alle Dateien (*)");
}

PlayerWindow::PlayerWindow(QWidget *parent) : QMainWindow(parent)
{
    createMenus();
    columns = new QSplitter(Qt::Horizontal);
    setCentralWidget(columns);
    left = new QSplitter(Qt::Vertical, columns);
    for (auto *split : {columns, left}) {
        split->setChildrenCollapsible(false);
        split->setHandleWidth(6);
    }
    screen = new QStackedWidget(left);
    screen->setMinimumSize(320, 180);
    screen->addWidget(createWelcome());
    player = new VideoSegmentPlayer;
    screen->addWidget(player);
    player->setFocusPolicy(Qt::StrongFocus);
    controls = new QScrollArea(left);
    controls->setFrameShape(QFrame::NoFrame);
    controls->setMinimumSize(460, 125);
    controls->setWidgetResizable(true);
    panel = new PlaybackPanel(player);
    controls->setWidget(panel);
    grid = new AksharaGrid(columns);
    // Das native QVideoWidget soll ohne Qt-Stylesheet zeichnen.
    screen->widget(0)->setStyleSheet(windowStyle);
    grid->setStyleSheet(windowStyle);
    panel->setStyleSheet(windowStyle);
    for (auto *split : {columns, left})
        split->handle(1)->setStyleSheet("QSplitterHandle { background: #cbd6d6; }"
                                         "QSplitterHandle:hover { background: #38958d; }");
    columns->setStretchFactor(0, 1);
    left->setStretchFactor(0, 1);
    auto *space = new QShortcut(Qt::Key_Space, player);
    space->setContext(Qt::WidgetWithChildrenShortcut);
    connect(space, &QShortcut::activated, panel, &PlaybackPanel::togglePlayback);
    connect(grid, &AksharaGrid::activated, this, &PlayerWindow::select);
    connect(grid, &AksharaGrid::addRequested, this, &PlayerWindow::addEntry);
    connect(grid, &AksharaGrid::moveRequested, this, &PlayerWindow::moveEntry);
    connect(grid, &AksharaGrid::removeRequested, this, &PlayerWindow::removeEntry);
    connect(panel->editor(), &TimeEditor::applyRequested, this, &PlayerWindow::applyDraft);
    connect(panel->editor(), &TimeEditor::draftChanged, this, [this] {
        saveFile->setEnabled(load == Load::Idle && (document.isModified() || panel->editor()->modified()));
    });
    connect(player, &VideoSegmentPlayer::changed, this, &PlayerWindow::checkLoad);
    connect(player, &VideoSegmentPlayer::failed, this, &PlayerWindow::failed);
    statusBar()->setSizeGripEnabled(false);
    updateWindow();
    restoreLayout();
}

void PlayerWindow::createMenus()
{
    auto *file = menuBar()->addMenu(tr("&Datei"));
    open = file->addAction(tr("Zuordnung ö&ffnen …"), this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Zuordnung öffnen"), lastFile, jsonFilter);
        if (!path.isEmpty())
            openMapping(path);
    }, QKeySequence::Open);
    create = file->addAction(tr("&Neue Zuordnung aus Video …"), this, [this] {
        const auto path = chooseVideo();
        if (!path.isEmpty())
            openFile(path);
    }, QKeySequence::New);
    file->addSeparator();
    saveFile = file->addAction(tr("&Speichern"), this, [this] { save(false); }, QKeySequence::Save);
    saveFile->setObjectName("save");
    saveAs = file->addAction(tr("Speichern &unter …"), this, [this] { save(true); }, QKeySequence::SaveAs);
    saveAs->setObjectName("saveAs");
    file->addSeparator();
    auto *quit = file->addAction(tr("&Beenden"), this, &QWidget::close, QKeySequence::Quit);
    quit->setObjectName("quit");
    auto *mode = menuBar()->addMenu(tr("&Modus"));
    practice = mode->addAction(tr("&Wiedergabeprüfung"));
    practice->setCheckable(true);
    practice->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_T));
    connect(practice, &QAction::triggered, this, [this](bool on) {
        switchMode(on ? Mode::Check : Mode::Learn);
    });
    edit = mode->addAction(tr("&Bearbeitungsmodus"));
    edit->setObjectName("edit");
    edit->setCheckable(true);
    edit->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
    connect(edit, &QAction::triggered, this, [this](bool on) {
        switchMode(on ? Mode::Edit : Mode::Learn);
    });
}

QWidget *PlayerWindow::createWelcome()
{
    auto *page = new QWidget;
    page->setObjectName("welcome");
    auto *layout = new QVBoxLayout(page);
    layout->setAlignment(Qt::AlignCenter);
    auto *title = new QLabel(QStringLiteral("वर्णमाला"));
    title->setObjectName("title");
    title->setFont(AksharaGrid::scriptFont(32));
    layout->addWidget(title, 0, Qt::AlignCenter);
    auto *brand = new QLabel(QStringLiteral("Varṇamālā"));
    QFont font = brand->font();
    font.setPointSize(19);
    brand->setFont(font);
    layout->addWidget(brand, 0, Qt::AlignCenter);
    subtitle = new QLabel;
    subtitle->setMinimumWidth(280);
    subtitle->setWordWrap(true);
    subtitle->setAlignment(Qt::AlignCenter);
    layout->addWidget(subtitle);
    choices = new QWidget;
    auto *actions = new QVBoxLayout(choices);
    actions->setContentsMargins(0, 10, 0, 0);
    auto *browse = new QPushButton(tr("Zuordnung öffnen …"));
    browse->setObjectName("open");
    auto *fromVideo = new QPushButton(tr("Neue Zuordnung aus Video …"));
    actions->addWidget(browse);
    actions->addWidget(fromVideo);
    connect(browse, &QPushButton::clicked, open, &QAction::trigger);
    connect(fromVideo, &QPushButton::clicked, create, &QAction::trigger);
    layout->addWidget(choices, 0, Qt::AlignCenter);
    return page;
}

void PlayerWindow::restoreLayout()
{
    const auto desktop = QGuiApplication::primaryScreen()->availableGeometry();
    resize(QSize(1160, 760).boundedTo(desktop.size()));
    if (restoreGeometry(settings.value("geometry").toByteArray())) {
        bool visible = false;
        for (auto *monitor : QGuiApplication::screens()) {
            const auto part = monitor->availableGeometry().intersected(frameGeometry());
            if (part.width() >= 240 && part.height() >= 120 && part.top() == frameGeometry().top())
                visible = true;
        }
        if (!visible) {
            resize(size().boundedTo(desktop.size()));
            move(desktop.center() - rect().center());
        }
    }
    if (!columns->restoreState(settings.value("columns").toByteArray()))
        columns->setSizes({width() * 2 / 3, width() / 3});
    if (!left->restoreState(settings.value("left").toByteArray()))
        left->setSizes({qMax(180, height() - 240), 190});
    columns->setChildrenCollapsible(false);
    left->setChildrenCollapsible(false);
    editLayout = settings.value("editLayout").toByteArray();
    grid->setIastVisible(settings.value("iast", true).toBool());
    panel->restorePreferences(settings);
    lastFile = settings.value("lastFile").toString();
}

void PlayerWindow::restoreLastFile()
{
    if (lastFile.isEmpty())
        return;
    if (QFileInfo(lastFile).isFile())
        openMapping(lastFile);
    else
        statusBar()->showMessage(tr("Letzte Zuordnung nicht gefunden: %1").arg(lastFile));
}

QString PlayerWindow::chooseVideo()
{
    return QFileDialog::getOpenFileName(this, tr("Lokales Video auswählen"),
        QStandardPaths::writableLocation(QStandardPaths::MoviesLocation),
        tr("Videos (*.webm *.mp4 *.mkv *.mov *.avi);;Alle Dateien (*)"));
}

void PlayerWindow::openFile(const QString &video)
{
    if (load == Load::Idle && confirmChanges())
        beginLoad(document.beginNew(video));
}

void PlayerWindow::openMapping(const QString &path)
{
    if (load == Load::Idle && confirmChanges())
        beginLoad(document.beginOpen(path));
}

void PlayerWindow::beginLoad(const QString &error)
{
    if (!error.isEmpty()) {
        statusBar()->showMessage(error);
        return;
    }
    if (document.needsReplacement()) {
        const auto missing = document.pendingVideo();
        if (QMessageBox::question(this, tr("Video fehlt"),
                tr("Das Video „%1“ ist nicht verfügbar. Ein Ersatzvideo auswählen?").arg(missing))
            != QMessageBox::Yes) {
            document.cancelOpen();
            return;
        }
        const auto path = chooseVideo();
        if (path.isEmpty() || QMessageBox::question(this, tr("Video neu verknüpfen"),
                tr("Diese Zuordnung mit „%1“ verknüpfen?").arg(path)) != QMessageBox::Yes) {
            document.cancelOpen();
            return;
        }
        const auto problem = document.confirmReplacement(path);
        if (!problem.isEmpty()) {
            document.cancelOpen();
            statusBar()->showMessage(problem);
            return;
        }
    }
    message.clear();
    load = Load::Opening;
    available = false;
    updateWindow();
    player->openFile(document.pendingVideo());
}

void PlayerWindow::checkLoad()
{
    if (load == Load::Idle || !player->ready())
        return;
    if (load == Load::Opening) {
        const auto error = document.activate(document.pendingVideo(), player->duration());
        if (!error.isEmpty()) {
            failed(error);
            return;
        }
        selected = -1;
        grid->setMapping(document.mapping());
        lastFile = document.filePath();
        // „Neue Zuordnung aus Video“ beginnt mit einem leeren Entwurf.
        showMode(lastFile.isEmpty() ? Mode::Edit
                 : document.mapping().aksharas.isEmpty() ? Mode::Check : Mode::Learn);
    } else if (document.duration() != player->duration()) {
        failed(tr("Die Dauer des bisherigen Videos hat sich geändert."));
        return;
    }
    load = Load::Idle;
    available = true;
    updateWindow();
}

void PlayerWindow::failed(const QString &error)
{
    message = error;
    available = false;
    if (load == Load::Opening && document.isActive()) {
        // Erst nach Rückkehr aus dem Qt-Signal die bisherige Quelle neu öffnen.
        load = Load::Restoring;
        QTimer::singleShot(0, this, [this] {
            if (load == Load::Restoring)
                player->openFile(document.mapping().video);
        });
    } else {
        load = Load::Idle;
    }
    document.cancelOpen();
    updateWindow();
}

void PlayerWindow::updateWindow()
{
    const bool idle = load == Load::Idle;
    open->setEnabled(idle);
    create->setEnabled(idle);
    saveFile->setEnabled(idle && (document.isModified() || panel->editor()->modified()));
    saveAs->setEnabled(idle && document.isActive());
    practice->setEnabled(available);
    edit->setEnabled(available);
    edit->setChecked(mode == Mode::Edit);
    practice->setChecked(mode == Mode::Check);
    grid->setEnabled(available);
    controls->setEnabled(available);
    const auto path = document.filePath().isEmpty() ? document.mapping().video : document.filePath();
    setWindowTitle((path.isEmpty() ? QString() : QFileInfo(path).fileName() + "[*] · ") + "Varṇamālā");
    setWindowModified(document.isModified());
    choices->setVisible(!available && idle);
    screen->setCurrentIndex(available && (selected >= 0 || mode != Mode::Learn) ? 1 : 0);
    subtitle->setVisible(available || !idle);
    subtitle->setText(!idle ? tr("Video wird geladen …")
        : !available ? QString()
        : document.mapping().aksharas.isEmpty() ? tr("Mit Strg+E Zeichen erfassen.")
        : tr("Wähle rechts ein Zeichen aus."));
    if (!message.isEmpty())
        statusBar()->showMessage(message);
    else if (!idle)
        statusBar()->showMessage(tr("Video wird geprüft …"));
    else if (available)
        statusBar()->showMessage((mode == Mode::Edit ? tr("Bearbeitungsmodus")
            : mode == Mode::Check ? tr("Wiedergabeprüfung") : tr("Lernmodus"))
            + "   ·   " + QFileInfo(document.mapping().video).fileName()
            + (player->hasAudio() ? QString() : tr("   ·   Keine Tonspur")));
    else
        statusBar()->showMessage(tr("Zuordnung öffnen oder mit einem lokalen Video beginnen."));
}

void PlayerWindow::switchMode(Mode next)
{
    if (confirmDraft()) {
        player->stopForModeChange();
        showMode(next);
        message.clear();
    }
    updateWindow();
}

void PlayerWindow::showMode(Mode next)
{
    if (mode == Mode::Edit && next != Mode::Edit) {
        editLayout = left->saveState();
        left->restoreState(normalLayout);
    } else if (mode != Mode::Edit && next == Mode::Edit) {
        normalLayout = left->saveState();
        if (!left->restoreState(editLayout)) {
            const int height = left->height() - left->handleWidth();
            const int tools = qBound(125, height - 220, 445);
            left->setSizes({height - tools, tools});
        }
    }
    mode = next;
    grid->setEditing(mode == Mode::Edit);
    refreshSelection();
    controls->ensureVisible(0, 0);
}

void PlayerWindow::refreshSelection()
{
    grid->setSelected(selected);
    panel->setSelection(document.mapping(), selected, mode == Mode::Check, mode == Mode::Edit);
}

void PlayerWindow::select(int index)
{
    if (!available)
        return;
    if (mode == Mode::Edit && (index == selected || !confirmDraft())) {
        grid->setSelected(selected);
        return;
    }
    if (mode != Mode::Learn)
        player->stopForModeChange();
    selected = index;
    refreshSelection();
    message.clear();
    updateWindow();
    const auto &entry = document.mapping().aksharas.at(index);
    if (mode == Mode::Learn && entry.segment)
        player->playSegment(entry.segment->start, entry.segment->end);
}

void PlayerWindow::addEntry()
{
    if (!confirmDraft())
        return;
    player->stopForModeChange();
    selected = -1;
    refreshSelection();
    panel->editor()->focusCharacter();
}

bool PlayerWindow::replaceEntries(const QVector<varnamala::Akshara> &entries, int selection)
{
    const auto problem = document.replaceEntries(entries);
    if (!problem.isEmpty()) {
        statusBar()->showMessage(problem);
        return false;
    }
    selected = selection;
    grid->setMapping(document.mapping());
    refreshSelection();
    message.clear();
    updateWindow();
    return true;
}

void PlayerWindow::moveEntry(int direction)
{
    if (selected < 0 || !confirmDraft())
        return;
    auto entries = document.mapping().aksharas;
    const int neighbor = varnamala::groupNeighbor(entries, selected, direction);
    if (neighbor < 0)
        return;
    entries.swapItemsAt(selected, neighbor);
    replaceEntries(entries, neighbor);
}

void PlayerWindow::removeEntry()
{
    if (selected < 0 || !confirmDraft())
        return;
    auto entries = document.mapping().aksharas;
    if (QMessageBox::question(this, tr("Zeichen löschen"),
        tr("„%1“ mitsamt seinen Zeitmarken löschen?").arg(entries.at(selected).devanagari),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    player->stopForModeChange();
    entries.removeAt(selected);
    replaceEntries(entries, -1);
}

bool PlayerWindow::applyDraft()
{
    auto *editor = panel->editor();
    if (!editor->modified())
        return true;
    if (!editor->valid())
        return false;
    auto entries = document.mapping().aksharas;
    if (selected < 0)
        entries.append(editor->entry());
    else
        entries[selected] = editor->entry();
    return replaceEntries(entries, selected < 0 ? entries.size() - 1 : selected);
}

bool PlayerWindow::confirmDraft()
{
    auto *editor = panel->editor();
    if (!editor->modified())
        return true;
    QMessageBox question(QMessageBox::Question, tr("Geänderter Entwurf"),
        editor->valid() ? tr("Den Entwurf in die Zuordnung übernehmen?")
                        : tr("Der Entwurf ist ungültig. Verwerfen oder zur Korrektur zurückkehren?"),
        QMessageBox::NoButton, this);
    auto *accept = question.addButton(tr("Übernehmen"), QMessageBox::AcceptRole);
    accept->setEnabled(editor->valid());
    auto *discard = question.addButton(tr("Verwerfen"), QMessageBox::DestructiveRole);
    auto *cancel = question.addButton(tr("Abbrechen"), QMessageBox::RejectRole);
    question.setDefaultButton(cancel);
    question.setEscapeButton(cancel);
    question.exec();
    if (question.clickedButton() == accept)
        return applyDraft();
    if (question.clickedButton() == discard) {
        editor->discard();
        return true;
    }
    return false;
}

void PlayerWindow::keyPressEvent(QKeyEvent *event)
{
    auto *focus = focusWidget();
    if (mode != Mode::Learn && event->modifiers() == Qt::NoModifier
        && (event->key() == Qt::Key_I || event->key() == Qt::Key_O)
        && !qobject_cast<QLineEdit *>(focus) && !qobject_cast<QComboBox *>(focus)
        && !qobject_cast<QAbstractSpinBox *>(focus)) {
        panel->editor()->mark(event->key() == Qt::Key_I);
        return;
    }
    QMainWindow::keyPressEvent(event);
}

bool PlayerWindow::save(bool choosePath)
{
    if (!confirmDraft())
        return false;
    auto path = document.filePath();
    if (choosePath || path.isEmpty()) {
        QFileDialog dialog(this, tr("Zuordnung speichern"), path, jsonFilter);
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix("json");
        if (dialog.exec() != QDialog::Accepted)
            return false;
        path = dialog.selectedFiles().value(0);
        if (path.isEmpty())
            return false;
    }
    const auto error = document.saveAs(path);
    if (!error.isEmpty()) {
        statusBar()->showMessage(error);
        return false;
    }
    message.clear();
    lastFile = document.filePath();
    updateWindow();
    return true;
}

bool PlayerWindow::confirmChanges()
{
    if (!confirmDraft())
        return false;
    if (!document.isModified())
        return true;
    const auto result = QMessageBox::question(this, tr("Ungespeicherte Zuordnung"),
        tr("Die Änderungen an der Zuordnung speichern?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return result == QMessageBox::Discard || (result == QMessageBox::Save && save(false));
}

void PlayerWindow::closeEvent(QCloseEvent *event)
{
    if (!confirmChanges()) {
        event->ignore();
        return;
    }
    settings.setValue("geometry", saveGeometry());
    settings.setValue("columns", columns->saveState());
    settings.setValue("left", mode == Mode::Edit ? normalLayout : left->saveState());
    settings.setValue("editLayout", mode == Mode::Edit ? left->saveState() : editLayout);
    settings.setValue("lastFile", lastFile);
    settings.setValue("iast", grid->iastVisible());
    panel->savePreferences(settings);
    // Das GStreamer-Widget fragt bei WinIdChange die Fensterkennung erneut ab.
    // Die Ausgabe lösen, bevor Qt das native Hauptfenster abbaut.
    load = Load::Idle;
    document.cancelOpen();
    player->closeFile();
    event->accept();
}

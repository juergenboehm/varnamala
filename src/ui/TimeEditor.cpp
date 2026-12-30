#include "TimeEditor.h"
#include "Timeline.h"
#include "AksharaGrid.h"
#include "model/MediaTime.h"
#include "player/VideoSegmentPlayer.h"

#include <QComboBox>
#include <QFontDatabase>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
QPushButton *button(const QString &label, const QString &id)
{
    auto *result = new QPushButton(label);
    result->setObjectName(id);
    return result;
}

QLineEdit *field(const QString &label, const QString &id)
{
    auto *result = new QLineEdit;
    result->setObjectName(id);
    result->setAccessibleName(label);
    result->setClearButtonEnabled(true);
    result->setMinimumWidth(84);
    return result;
}
}

TimeEditor::TimeEditor(VideoSegmentPlayer *source) : player(source)
{
    auto *rows = new QVBoxLayout(this);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(5);
    metadata = new QWidget;
    auto *fields = new QGridLayout(metadata);
    fields->setContentsMargins(0, 0, 0, 0);
    character = field(tr("Devanāgarī"), "devanagari");
    character->setFont(AksharaGrid::scriptFont(15));
    iast = field(tr("IAST"), "iast");
    group = new QComboBox;
    group->setObjectName("groupName");
    group->setAccessibleName(tr("Lautgruppe"));
    group->setEditable(true);
    group->setCompleter(nullptr);
    group->setInsertPolicy(QComboBox::NoInsert);
    group->setMaxVisibleItems(16);
    group->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    group->setMinimumContentsLength(8);
    fields->addWidget(new QLabel(tr("Devanāgarī")), 0, 0);
    fields->addWidget(new QLabel(tr("IAST")), 0, 1);
    fields->addWidget(new QLabel(tr("Lautgruppe")), 0, 2);
    fields->addWidget(character, 1, 0);
    fields->addWidget(iast, 1, 1);
    fields->addWidget(group, 1, 2);
    fields->setColumnStretch(0, 2);
    fields->setColumnStretch(1, 2);
    fields->setColumnStretch(2, 3);
    rows->addWidget(metadata);

    const auto fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    auto *progress = new QHBoxLayout;
    position = new QLabel;
    position->setObjectName("position");
    duration = new QLabel;
    position->setFont(fixed);
    duration->setFont(fixed);
    timeline = new Timeline;
    progress->addWidget(position);
    progress->addWidget(timeline, 1);
    progress->addWidget(duration);
    rows->addLayout(progress);

    auto *transport = new QHBoxLayout;
    freePlay = button(tr("Frei abspielen"), "freePlay");
    freePlay->setMinimumWidth(freePlay->sizeHint().width());
    transport->addWidget(freePlay);
    steps = new QWidget;
    auto *fine = new QHBoxLayout(steps);
    fine->setContentsMargins(0, 0, 0, 0);
    increment = new QComboBox;
    increment->setObjectName("increment");
    increment->setAccessibleName(tr("Feinschritt"));
    increment->addItem("±33 ms", 33);
    increment->addItem("±100 ms", 100);
    increment->setToolTip(tr("Schrittweite für Video und Zeitmarken"));
    fine->addWidget(increment);
    auto *back = button(tr("−"), "back");
    auto *forward = button(tr("+"), "forward");
    back->setAccessibleName(tr("Video zurück"));
    forward->setAccessibleName(tr("Video vor"));
    for (auto *key : {back, forward}) {
        key->setFixedWidth(34);
        fine->addWidget(key);
    }
    transport->addWidget(steps);
    transport->addStretch();
    span = new QLabel;
    span->setObjectName("span");
    transport->addWidget(span);
    rows->addLayout(transport);

    auto *marks = new QGridLayout;
    start = field(tr("Anfang"), "segmentStart");
    end = field(tr("Ende"), "segmentEnd");
    markIn = button(tr("Anfang (I)"), "markIn");
    markOut = button(tr("Ende (O)"), "markOut");
    markIn->setToolTip(tr("Aktuelle Position als Anfang setzen (I)"));
    markOut->setToolTip(tr("Aktuelle Position als Ende setzen (O)"));
    auto *jump = button(tr("Zum Anfang"), "jump");
    clearTimes = button(tr("Zeitmarken entfernen"), "clearTimes");
    auto *jumpEnd = button(tr("Zum Ende"), "jumpEnd");
    for (int row = 0; row < 2; ++row) {
        auto *time = row == 0 ? start : end;
        time->setFont(fixed);
        time->setMinimumWidth(QFontMetrics(fixed).horizontalAdvance("00:00.000") + 32);
        time->setPlaceholderText("mm:ss.mmm");
        marks->addWidget(row == 0 ? markIn : markOut, row, 0);
        marks->addWidget(time, row, 1);
        auto *go = row == 0 ? jump : jumpEnd;
        go->setEnabled(false);
        for (int direction : {-1, 1}) {
            auto *key = button(direction < 0 ? "−" : "+", time->objectName() + (direction < 0 ? "Less" : "More"));
            key->setFixedWidth(34);
            key->setToolTip(time->accessibleName() + (direction < 0 ? tr(" früher") : tr(" später")));
            key->setAccessibleName(key->toolTip());
            key->setEnabled(false);
            connect(time, &QLineEdit::textChanged, key, [this, key](const QString &text) {
                const auto ms = MediaTime::parse(text);
                key->setEnabled(ms && *ms <= player->duration());
            });
            marks->addWidget(key, row, direction < 0 ? 2 : 3);
            connect(key, &QPushButton::clicked, this, [this, time, direction] { step(time, direction); });
        }
        marks->addWidget(go, row, 4);
        connect(go, &QPushButton::clicked, this, [this, time] {
            player->seek(MediaTime::parse(time->text()).value_or(-1));
        });
        connect(time, &QLineEdit::textChanged, this, [this, time, go] {
            const auto ms = MediaTime::parse(time->text());
            go->setEnabled(ms && *ms <= player->duration());
            validate();
        });
    }
    marks->setColumnStretch(1, 1);
    rows->addLayout(marks);

    auto *probe = new QHBoxLayout;
    preview = button(tr("Probe abspielen"), "preview");
    segment = button(tr("Abschnitt abspielen"), "segment");
    probe->addWidget(preview);
    probe->addWidget(segment);
    probe->addWidget(clearTimes);
    probe->addStretch();
    draftState = new QLabel;
    draftState->setObjectName("draftState");
    probe->addWidget(draftState);
    rows->addLayout(probe);
    hint = new QLabel;
    hint->setObjectName("editorHint");
    hint->setTextFormat(Qt::PlainText);
    hint->setWordWrap(true);
    auto *bottom = new QHBoxLayout;
    bottom->addWidget(hint, 1);
    actions = new QWidget;
    auto *buttons = new QHBoxLayout(actions);
    buttons->setContentsMargins(0, 0, 0, 0);
    apply = button(tr("Übernehmen"), "apply");
    revert = button(tr("Verwerfen"), "revert");
    buttons->addWidget(apply);
    buttons->addWidget(revert);
    bottom->addWidget(actions, 0, Qt::AlignRight);
    rows->addLayout(bottom);
    rows->addStretch();

    connect(character, &QLineEdit::textChanged, this, &TimeEditor::validate);
    connect(iast, &QLineEdit::textChanged, this, &TimeEditor::validate);
    connect(group, &QComboBox::currentTextChanged, this, &TimeEditor::validate);
    connect(apply, &QPushButton::clicked, this, &TimeEditor::applyRequested);
    connect(revert, &QPushButton::clicked, this, &TimeEditor::discard);
    connect(clearTimes, &QPushButton::clicked, this, [this] {
        start->clear();
        end->clear();
    });
    connect(freePlay, &QPushButton::clicked, this, [this] {
        if (freePlaybackActive())
            player->pause();
        else
            player->playFree();
    });
    connect(preview, &QPushButton::clicked, this, [this] {
        if (valid() && candidate.segment)
            player->preview(candidate.segment->start, candidate.segment->end);
    });
    connect(segment, &QPushButton::clicked, this, [this] {
        if (!editing && valid() && candidate.segment)
            player->playSegment(candidate.segment->start, candidate.segment->end);
    });
    connect(markIn, &QPushButton::clicked, this, [this] { mark(true); });
    connect(markOut, &QPushButton::clicked, this, [this] { mark(false); });
    connect(back, &QPushButton::clicked, this, [this] { step(nullptr, -1); });
    connect(forward, &QPushButton::clicked, this, [this] { step(nullptr, 1); });
    connect(timeline, &QSlider::sliderPressed, this, [this] {
        player->pause();
        enableMarking();
    });
    connect(timeline, &Timeline::dragging, this, [this](qint64 ms) {
        position->setText(MediaTime::format(ms));
    });
    connect(timeline, &Timeline::seekRequested, player, &VideoSegmentPlayer::seek);
    connect(player, &VideoSegmentPlayer::positionChanged, this, &TimeEditor::showPosition);
    connect(player, &VideoSegmentPlayer::changed, this, &TimeEditor::updatePlayer);
}

void TimeEditor::load(const varnamala::Mapping &source, int selection, bool edit)
{
    mapping = source;
    index = selection;
    editing = edit;
    original = index >= 0 ? varnamala::EntryDraft::fromEntry(mapping.aksharas.at(index))
                          : varnamala::EntryDraft{};
    if (!editing && original.start.isEmpty()) {
        original.start = MediaTime::format(0);
        original.end = MediaTime::format(player->duration());
    }
    metadata->setVisible(editing);
    actions->setVisible(editing);
    draftState->setVisible(editing);
    segment->setVisible(!editing);
    loading = true;
    group->clear();
    group->addItems(varnamala::standardGroups());
    for (const auto &g : mapping.groups()) {
        if (group->findText(g.name) < 0)
            group->addItem(g.name);
    }
    loading = false;
    discard();
    updatePlayer();
}

void TimeEditor::discard()
{
    loading = true;
    character->setText(original.devanagari);
    iast->setText(original.iast);
    group->setCurrentIndex(group->findText(original.group));
    group->setEditText(original.group);
    start->setText(original.start);
    end->setText(original.end);
    loading = false;
    validate();
}

void TimeEditor::focusCharacter()
{
    character->setFocus();
    character->selectAll();
}

varnamala::EntryDraft TimeEditor::fields() const
{
    return {character->text(), iast->text(), group->currentText(), start->text(), end->text()};
}

bool TimeEditor::modified() const
{
    return editing && !(fields() == original);
}

void TimeEditor::validate()
{
    if (loading)
        return;
    const auto draft = fields();
    const bool dirty = editing && !(draft == original);
    candidate = {};
    std::optional<varnamala::Segment> range;
    const auto timeError = draft.checkTimes(player->duration(), range);
    error = timeError;
    if (error.isEmpty() && editing)
        error = draft.validate(mapping, index, player->duration(), candidate);
    else if (!editing)
        candidate.segment = range;
    for (auto *time : {start, end}) {
        time->setToolTip(timeError);
        time->setStyleSheet(timeError.isEmpty() ? QString() :
                           "QLineEdit { border: 1px solid #af442f; border-radius: 3px; padding: 3px; }");
    }
    timeline->showSection(range);
    span->setText(tr("Dauer  %1").arg(range ? MediaTime::format(range->end - range->start) : "—"));
    const bool testable = valid() && range.has_value();
    preview->setEnabled(testable);
    segment->setEnabled(testable);
    apply->setEnabled(dirty && valid());
    revert->setEnabled(dirty);
    clearTimes->setEnabled(!draft.start.isEmpty() || !draft.end.isEmpty());
    draftState->setText(dirty ? tr("Entwurf •") : QString());
    QString info;
    if (!valid() && (dirty || index >= 0 || !editing))
        info = error;
    else if (editing && index == -1 && !dirty)
        info = tr("Devanāgarī, IAST und Lautgruppe für das neue Zeichen eingeben.");
    else if (!range)
        info = tr("Ohne Zeitmarken. Das Zeichen lässt sich später ergänzen.");
    else {
        const auto overlaps = mapping.overlaps(*range, index);
        if (!overlaps.isEmpty())
            info = tr("Überschneidung mit %1").arg(overlaps.join(", "));
    }
    hint->setText(info);
    hint->setVisible(!info.isEmpty());
    hint->setStyleSheet(!valid() && dirty ? "color: #a83323" : "color: #775422");
    emit draftChanged();
}

void TimeEditor::step(QLineEdit *time, int direction)
{
    const auto current = time ? MediaTime::parse(time->text()) : std::optional<qint64>(player->position());
    if (!current || *current > player->duration())
        return;
    const int delta = increment->currentData().toInt() * direction;
    const auto next = qBound<qint64>(0, *current + delta, player->duration());
    if (time)
        time->setText(MediaTime::format(next));
    else
        player->seek(next);
}

void TimeEditor::mark(bool beginning)
{
    if (!isVisible() || !isEnabled() || !player->ready() || timeline->isSliderDown())
        return;
    (beginning ? start : end)->setText(MediaTime::format(player->position()));
}

void TimeEditor::enableMarking()
{
    const bool enabled = player->ready() && !timeline->isSliderDown();
    markIn->setEnabled(enabled);
    markOut->setEnabled(enabled);
    steps->setEnabled(enabled);
}

void TimeEditor::showPosition(qint64 ms)
{
    if (timeline->isSliderDown())
        return;
    timeline->showPosition(ms);
    position->setText(MediaTime::format(ms));
}

bool TimeEditor::freePlaybackActive() const
{
    return !player->hasSection() && (player->playing() || player->startPending());
}

void TimeEditor::updatePlayer()
{
    freePlay->setText(freePlaybackActive() ? tr("Halt") : tr("Frei abspielen"));
    enableMarking();
    timeline->setEnabled(player->ready());
    timeline->setDuration(player->duration());
    duration->setText(MediaTime::format(player->duration()));
    showPosition(player->position());
}

#include "PlaybackPanel.h"
#include "AksharaGrid.h"
#include "TimeEditor.h"
#include "player/VideoSegmentPlayer.h"

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStyle>
#include <QVBoxLayout>

PlaybackPanel::PlaybackPanel(VideoSegmentPlayer *source) : player(source)
{
    setObjectName("playback");
    setAttribute(Qt::WA_StyledBackground);
    auto *rows = new QVBoxLayout(this);
    rows->setContentsMargins(18, 12, 18, 14);
    rows->setSpacing(7);
    auto *selection = new QHBoxLayout;
    selection->setSpacing(14);
    glyph = new QLabel;
    glyph->setFont(AksharaGrid::scriptFont(30));
    glyph->setTextFormat(Qt::PlainText);
    selection->addWidget(glyph);
    auto *details = new QVBoxLayout;
    details->setSpacing(2);
    name = new QLabel;
    name->setObjectName("selection");
    name->setTextFormat(Qt::PlainText);
    name->setWordWrap(true);
    name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    status = new QLabel;
    status->setObjectName("status");
    details->addWidget(name);
    details->addWidget(status);
    selection->addLayout(details, 1);
    play = new QPushButton(tr("Wiedergabe"));
    play->setObjectName("play");
    restart = new QPushButton(tr("Von vorn"));
    restart->setObjectName("restart");
    selection->addWidget(play);
    selection->addWidget(restart);
    rows->addLayout(selection);

    loop = new QWidget;
    auto *transport = new QHBoxLayout(loop);
    transport->setContentsMargins(0, 0, 0, 0);
    repeat = new QCheckBox(tr("Wiederholen"));
    repeat->setObjectName("repeat");
    delay = new QSpinBox;
    delay->setAccessibleName(tr("Schreibpause"));
    delay->setRange(0, 30);
    delay->setSuffix(tr(" s"));
    delay->setValue(player->delaySeconds());
    transport->addWidget(repeat);
    transport->addSpacing(10);
    transport->addWidget(new QLabel(tr("Schreibpause")));
    transport->addWidget(delay);
    transport->addStretch();
    rows->addWidget(loop);
    tempo = new QComboBox;
    tempo->setObjectName("tempo");
    tempo->addItem("1,0×", 1.0);
    tempo->addItem("0,75×", 0.75);
    tempo->addItem("0,5×", 0.5);
    tempo->setAccessibleName(tr("Tempo"));
    auto *sound = new QHBoxLayout;
    volume = new QSlider(Qt::Horizontal);
    volume->setAccessibleName(tr("Lautstärke"));
    volume->setRange(0, 100);
    volume->setValue(50);
    volume->setMaximumWidth(140);
    player->setVolume(volume->value());
    sound->addWidget(new QLabel(tr("Lautstärke")));
    sound->addWidget(volume);
    sound->addStretch();
    sound->addWidget(new QLabel(tr("Tempo")));
    sound->addWidget(tempo);
    rows->addLayout(sound);
    tools = new TimeEditor(player);
    rows->addWidget(tools);
    rows->addStretch();
    connect(restart, &QPushButton::clicked, this, &PlaybackPanel::restartSection);
    connect(player, &VideoSegmentPlayer::changed, this, &PlaybackPanel::updateControls);
    connect(repeat, &QCheckBox::toggled, player, &VideoSegmentPlayer::setRepeating);
    connect(delay, QOverload<int>::of(&QSpinBox::valueChanged),
            player, &VideoSegmentPlayer::setDelaySeconds);
    connect(volume, &QSlider::valueChanged, player, &VideoSegmentPlayer::setVolume);
    connect(tempo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this] { player->setRate(tempo->currentData().toDouble()); });
    connect(play, &QPushButton::clicked, this, &PlaybackPanel::togglePlayback);
    setSelection({}, -1, false, false);
}

void PlaybackPanel::setSelection(const varnamala::Mapping &mapping, int index, bool testing, bool editing)
{
    const auto *entry = index >= 0 ? &mapping.aksharas.at(index) : nullptr;
    section = entry ? entry->segment : std::nullopt;
    glyph->setText(entry ? entry->devanagari : QString());
    glyph->setVisible(entry);
    name->setText(entry ? entry->iast + "  ·  " + varnamala::displayGroup(entry->group)
                        : editing ? tr("Neues Zeichen") : tr("Keine Auswahl"));
    practice = testing || editing;
    tools->load(mapping, index, editing);
    tools->setVisible(practice);
    loop->setVisible(!editing);
    restart->setVisible(!practice);
    updateControls();
}

void PlaybackPanel::restorePreferences(const QSettings &settings)
{
    volume->setValue(settings.value("volume", 50).toInt());
    delay->setValue(settings.value("delay", 2).toInt());
    tempo->setCurrentIndex(qBound(0, settings.value("tempo", 0).toInt(), tempo->count() - 1));
}

void PlaybackPanel::savePreferences(QSettings &settings) const
{
    settings.setValue("volume", volume->value());
    settings.setValue("delay", delay->value());
    settings.setValue("tempo", tempo->currentIndex());
}

void PlaybackPanel::updateControls()
{
    const bool ready = player->ready();
    using State = VideoSegmentPlayer::State;
    const auto state = player->state();
    setEnabled(ready || player->seeking());
    play->setEnabled(practice || section.has_value());
    restart->setEnabled(section.has_value());
    const QSignalBlocker blockRepeat(repeat);
    repeat->setChecked(player->repeating());
    const bool canPause = player->playing() || player->startPending();
    QString label = tr("Wiedergabe");
    if (canPause)
        label = tr("Pause");
    else if (state == State::RepeatWait)
        label = tr("Abbrechen");
    else if (state == State::Paused)
        label = tr("Fortsetzen");
    else if (state == State::Finished)
        label = tr("Erneut");
    play->setText(label);
    play->setIcon(style()->standardIcon(canPause || state == State::RepeatWait
                                       ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
    QString text;
    switch (state) {
    case State::Empty: text = tr("Keine Zuordnung geöffnet"); break;
    case State::Loading: text = tr("Video wird geladen …"); break;
    case State::Ready: text = tr("Bereit"); break;
    case State::Seeking: text = tr("Suche Anfang …"); break;
    case State::FreePlaying: text = tr("Freie Wiedergabe"); break;
    case State::SegmentPlaying: text = tr("Abschnitt läuft"); break;
    case State::Paused: text = tr("Pausiert"); break;
    case State::Finished: text = tr("Ende erreicht"); break;
    case State::RepeatWait: text = tr("Schreibpause"); break;
    case State::Error: text = tr("Video nicht verfügbar"); break;
    }
    status->setText(text);
}

void PlaybackPanel::restartSection()
{
    if (section && !practice)
        player->playSegment(section->start, section->end);
}

void PlaybackPanel::togglePlayback()
{
    if (!isEnabled() || !play->isEnabled())
        return;
    if (player->playing() || player->startPending()
        || player->state() == VideoSegmentPlayer::State::RepeatWait)
        player->pause();
    else if (!practice && !player->hasSection())
        restartSection();
    else
        player->resume();
}

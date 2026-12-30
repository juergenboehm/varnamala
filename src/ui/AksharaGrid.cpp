#include "AksharaGrid.h"

#include <QCheckBox>
#include <QFontDatabase>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

namespace {
// QPushButton berechnet sonst die Größe allein aus seinem eigenen (leeren) Text.
class LetterButton final : public QPushButton
{
public:
    using QPushButton::QPushButton;
    QSize sizeHint() const override { return layout()->sizeHint(); }
    QSize minimumSizeHint() const override { return layout()->minimumSize(); }
};
}

QFont AksharaGrid::scriptFont(int points)
{
    const auto families = QFontDatabase().families(QFontDatabase::Devanagari);
    const auto name = families.contains("Noto Serif Devanagari")
        ? QStringLiteral("Noto Serif Devanagari") : families.value(0);
    return QFont(name, points);
}

AksharaGrid::AksharaGrid(QWidget *parent) : QWidget(parent)
{
    setObjectName("aksharas");
    setAttribute(Qt::WA_StyledBackground);
    setMinimumWidth(210);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *heading = new QHBoxLayout;
    heading->setContentsMargins(16, 14, 16, 6);
    auto *title = new QLabel(tr("Akṣaras"));
    title->setObjectName("gridTitle");
    heading->addWidget(title, 1);
    iast = new QCheckBox("IAST");
    iast->setChecked(true);
    iast->setToolTip(tr("Umschrift im Raster anzeigen"));
    heading->addWidget(iast);
    layout->addLayout(heading);

    warning = new QLabel;
    warning->setWordWrap(true);
    warning->setMargin(12);
    layout->addWidget(warning);
    area = new QScrollArea;
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    content = new QWidget;
    content->setObjectName("letters");
    grid = new QGridLayout(content);
    grid->setContentsMargins(14, 0, 14, 14);
    grid->setSpacing(6);
    grid->setAlignment(Qt::AlignTop);
    area->setWidget(content);
    layout->addWidget(area);
    actions = new QWidget;
    auto *buttons = new QGridLayout(actions);
    buttons->setContentsMargins(10, 4, 10, 10);
    auto *add = new QPushButton(tr("Zeichen hinzufügen"));
    add->setObjectName("addEntry");
    earlier = new QPushButton("↑");
    later = new QPushButton("↓");
    earlier->setObjectName("moveEarlier");
    later->setObjectName("moveLater");
    earlier->setToolTip(tr("Zeichen innerhalb der Lautgruppe nach vorn verschieben"));
    later->setToolTip(tr("Zeichen innerhalb der Lautgruppe nach hinten verschieben"));
    for (auto *key : {earlier, later}) {
        key->setFixedWidth(36);
        key->setAccessibleName(key->toolTip());
    }
    remove = new QPushButton(tr("Löschen …"));
    remove->setObjectName("removeEntry");
    remove->setAccessibleName(tr("Zeichen löschen"));
    buttons->addWidget(add, 0, 0, 1, 3);
    buttons->addWidget(earlier, 1, 0);
    buttons->addWidget(later, 1, 1);
    buttons->addWidget(remove, 1, 2);
    layout->addWidget(actions);
    actions->hide();
    connect(add, &QPushButton::clicked, this, &AksharaGrid::addRequested);
    connect(earlier, &QPushButton::clicked, this, [this] { emit moveRequested(-1); });
    connect(later, &QPushButton::clicked, this, [this] { emit moveRequested(1); });
    connect(remove, &QPushButton::clicked, this, &AksharaGrid::removeRequested);
    empty = new QLabel(content);
    empty->setWordWrap(true);
    empty->setMargin(4);
    area->viewport()->installEventFilter(this);
    content->installEventFilter(this);
    connect(iast, &QCheckBox::toggled, this, [this](bool visible) {
        for (auto *caption : captions)
            caption->setVisible(visible);
    });
    setMapping({});
}

void AksharaGrid::setIastVisible(bool visible)
{
    iast->setChecked(visible);
}

bool AksharaGrid::iastVisible() const
{
    return iast->isChecked();
}

void AksharaGrid::setMapping(const varnamala::Mapping &mapping)
{
    qDeleteAll(headers);
    // Beim Bestätigen eines Entwurfs kann eine Taste noch ihr clicked-Signal senden.
    for (auto *key : keys) {
        key->removeEventFilter(this);
        grid->removeWidget(key);
        key->hide();
        key->setObjectName({});
        key->deleteLater();
    }
    assigned.clear();
    headers.clear();
    keys.clear();
    captions.clear();
    groups = mapping.groups();
    const auto font = scriptFont(23);
    const QFontMetrics metrics(font);
    bool supported = metrics.inFont(QChar(0x0915));
    for (const auto &group : groups) {
        auto *header = new QLabel(group.name, content);
        header->setTextFormat(Qt::PlainText);
        header->setObjectName("group");
        header->setWordWrap(true);
        header->setToolTip(tr("Die Lautgruppen werden automatisch angeordnet."));
        headers.append(header);
    }
    for (const auto &entry : mapping.aksharas) {
        for (auto ch : entry.devanagari.toUcs4())
            if (QChar::isPrint(ch) && !metrics.inFontUcs4(ch))
                supported = false;
        auto *key = new LetterButton(content);
        key->setObjectName("letter");
        key->setCheckable(true);
        assigned.append(entry.segment.has_value());
        key->setEnabled(!actions->isHidden() || entry.segment.has_value());
        key->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        auto *box = new QVBoxLayout(key);
        box->setContentsMargins(4, 6, 4, 6);
        box->setSpacing(0);
        auto addText = [box](const QString &text) {
            auto *label = new QLabel(text);
            label->setTextFormat(Qt::PlainText);
            label->setAlignment(Qt::AlignCenter);
            label->setAttribute(Qt::WA_TransparentForMouseEvents);
            box->addWidget(label);
            return label;
        };
        auto *glyph = addText(entry.devanagari);
        glyph->setFont(font);
        auto *caption = addText(entry.iast);
        caption->setVisible(iastVisible());
        captions.append(caption);
        QString description = entry.devanagari + " · " + entry.iast;
        if (!entry.segment) {
            addText(tr("Ohne Zeit"));
            description += tr(" · Keine Zeitmarken");
        }
        auto color = [key, assigned = entry.segment.has_value()](bool selected) {
            for (auto *label : key->findChildren<QLabel *>())
                label->setStyleSheet(selected ? "color: white" : assigned ? "color: #183541" : "color: #66787d");
        };
        color(false);
        connect(key, &QPushButton::toggled, key, color);
        key->setAccessibleName(description);
        key->setToolTip(description);
        const int index = keys.size();
        key->installEventFilter(this);
        connect(key, &QPushButton::clicked, this, [this, index] {
            setSelected(index);
            emit activated(index);
        });
        keys.append(key);
    }
    warning->setText(tr("Devanāgarī-Schrift unvollständig. Bitte z. B. Noto Serif Devanagari installieren."));
    warning->setVisible(!supported);
    empty->setText(mapping.video.isEmpty() ? tr("Öffne eine Zuordnung, um die Zeichen zu sehen.")
                                           : tr("Diese Zuordnung enthält noch keine Zeichen."));
    empty->setVisible(groups.isEmpty());
    columns = 0;
    arrange();
    QWidget *previous = iast;
    for (const auto &group : groups) {
        for (const int index : group.indices) {
            setTabOrder(previous, keys[index]);
            previous = keys[index];
        }
    }
    setSelected(-1);
}

void AksharaGrid::arrange()
{
    const int count = qBound(1, (area->viewport()->width() - 22)
                              / qMax(64, fontMetrics().horizontalAdvance("Ohne Zeit") + 16), 10);
    if (count == columns)
        return;
    columns = count;
    while (auto *item = grid->takeAt(0))
        delete item;
    rows.clear();
    if (groups.isEmpty())
        grid->addWidget(empty, 0, 0);
    int line = 0;
    for (int i = 0; i < groups.size(); ++i) {
        grid->addWidget(headers[i], line++, 0, 1, columns);
        const auto &indices = groups[i].indices;
        for (int start = 0; start < indices.size(); start += columns) {
            const auto row = indices.mid(start, columns);
            rows.append(row);
            for (int c = 0; c < row.size(); ++c)
                grid->addWidget(keys[row[c]], line, c);
            ++line;
        }
    }
    for (int c = 0; c < grid->columnCount(); ++c)
        grid->setColumnStretch(c, !groups.isEmpty() && c < columns ? 1 : 0);
}

void AksharaGrid::setEditing(bool enabled)
{
    actions->setVisible(enabled);
    for (int i = 0; i < keys.size(); ++i)
        keys[i]->setEnabled(enabled || assigned[i]);
}

void AksharaGrid::setSelected(int index)
{
    remove->setEnabled(index >= 0);
    earlier->setEnabled(false);
    later->setEnabled(false);
    for (const auto &group : groups) {
        const int offset = group.indices.indexOf(index);
        if (offset >= 0) {
            earlier->setEnabled(offset > 0);
            later->setEnabled(offset + 1 < group.indices.size());
            break;
        }
    }
    for (int i = 0; i < keys.size(); ++i)
        keys[i]->setChecked(i == index);
    if (index >= 0)
        area->ensureWidgetVisible(keys.at(index));
}

bool AksharaGrid::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() == QEvent::Resize && (object == area->viewport() || object == content)) {
        if (object == area->viewport())
            arrange();
        // Auch die IAST-Umschrift ändert die Höhe des Inhalts, obwohl der
        // sichtbare Ausschnitt gleich groß bleibt. Erst nach dem Umbruch scrollen.
        QTimer::singleShot(0, this, [this] {
            auto *target = qobject_cast<QPushButton *>(focusWidget());
            if (!keys.contains(target)) {
                target = nullptr;
                for (auto *key : keys)
                    if (key->isChecked())
                        target = key;
            }
            if (target)
                area->ensureWidgetVisible(target);
        });
    }
    auto *button = qobject_cast<QPushButton *>(object);
    if (button && event->type() == QEvent::FocusIn)
        area->ensureWidgetVisible(button);
    if (button && event->type() == QEvent::KeyPress) {
        const auto key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            button->click();
            return true;
        }
        if (key >= Qt::Key_Left && key <= Qt::Key_Down) {
            moveFocus(keys.indexOf(button), key);
            return true;
        }
    }
    return QWidget::eventFilter(object, event);
}

void AksharaGrid::moveFocus(int index, int key)
{
    const int step = key == Qt::Key_Right || key == Qt::Key_Down ? 1 : -1;
    for (int r = 0; r < rows.size(); ++r) {
        const int column = rows[r].indexOf(index);
        if (column < 0)
            continue;
        const bool horizontal = key == Qt::Key_Left || key == Qt::Key_Right;
        for (int i = horizontal ? r : r + step; i >= 0 && i < rows.size(); i += step) {
            const auto &row = rows[i];
            int best = -1;
            for (int c = 0; c < row.size(); ++c) {
                if (!keys[row[c]]->isEnabled() || (horizontal && (c - column) * step <= 0))
                    continue;
                if (best < 0 || qAbs(c - column) < qAbs(best - column))
                    best = c;
            }
            if (best >= 0) {
                keys[row[best]]->setFocus(Qt::TabFocusReason);
                return;
            }
            if (horizontal)
                return;
        }
        return;
    }
}

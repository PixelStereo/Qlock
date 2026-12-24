#include <pxs/devicemanager/IconRail.h>
#include <pxs/devicemanager/RailIcons.h>
#include <pxs/AppMenu.h>
#include <pxs/LoopPump.h>
#include <pxs/Scenario.h>
#include <pxs/Theme.h>
#include <pxs/devicemanager/StandardPages.h>

#include <QtWidgets>
#include <QJsonDocument>
#include <QSaveFile>
#include "logo.hpp"
#ifdef QLOCK_TESTS
#include "../test/oscquery_load.h"
#include "../test/preset_fades.h"
#include <QUdpSocket>
#endif

namespace dm = pxs::devicemanager;
static constexpr auto projectFormat = "qlock-4";
static const QString autosaveKey = QStringLiteral("autosave/") + projectFormat;
namespace scenario = pxs::scenario;
namespace tl = pxs::core::timeline;

static void demo(scenario::Scenario &show);
static void krumbDemo(scenario::Scenario &show, const QString &host, quint16 port);

class RehearsalTabs final : public QTabWidget
{
public:
    using QTabWidget::QTabWidget;
    QSize sizeHint() const override { return {650, 185}; }
};

class Workspace final : public QMainWindow
{
public:
    Workspace(scenario::Scenario &show, QJsonObject empty)
        : m_show(show), m_context(show.context()), m_empty(std::move(empty))
    {
        m_context.history.setStack(&m_undo);
        resize(1510, 900);
        setDockOptions(AllowNestedDocks | AllowTabbedDocks | GroupedDragging);
        setWindowTitle(qApp->applicationDisplayName());
        setTabPosition(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea, QTabWidget::North);
        m_saved = project();
        m_workspace = new QStackedWidget;
        auto *editing = new QStackedWidget;
        m_workspace->addWidget(m_show.setupView(&m_undo));
        editing->addWidget(m_show.timelineEditor(&m_undo));
        auto *composition = new QWidget;
        auto *layout = new QHBoxLayout(composition);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        m_rail = new dm::IconRail;
        m_rail->setAccessibleName(tr("Compose sections"));
        auto *pages = new QStackedWidget;
        pages->setObjectName("composition");
        layout->addWidget(m_rail);
        layout->addWidget(pages, 1);
        namespace icons = dm::railicons;
        std::vector<dm::IconRail::Item> items;
        const auto page = [&](QString label, dm::IconRail::Icon icon, QString hint, QWidget *widget) {
            items.push_back({label, icon, false, hint, {}});
            pages->addWidget(widget);
        };
        page(tr("Timelines"), icons::timeline, tr("Choose a timeline and edit its tracks"), editing);
        page(tr("Rules"), icons::ports, tr("Connect triggers to actions"), m_show.interactionEditor());
        page(tr("Variables"), icons::dmx, tr("Map inputs to show variables"), m_show.variablesView());
        page(tr("Graph"), icons::oscquery, tr("Explore links between show elements"), m_show.graphView(&m_undo));
        page(tr("Sequence"), icons::log, tr("Arrange cues and transitions"), m_show.sequenceEditor(&m_undo));
        page(tr("Score"), icons::timecode, tr("Review show timing"), m_show.scoreView(false));
        page(tr("Presets"), [](QPainter &p, const QRectF &box) {
            icons::draw(p, box, [](QPainterPath &path, QPainter &) {
                for (int x : {1, 10}) for (int y : {1, 10}) path.addRoundedRect(x, y, 7, 7, 1.5, 1.5);
            });
        }, tr("Edit saved values and fades"), m_show.presetEditor());
        page(tr("Activity"), icons::audio, tr("Monitor show activity"), m_show.activityView());
        m_rail->setItems(std::move(items));
        m_rail->picked = [pages](int index) { pages->setCurrentIndex(index); };
        m_rail->setCurrent(0);
        m_workspace->addWidget(composition);
        connect(&m_show, &scenario::Scenario::timelineEditorRequested, this, [this] { compose(0); });
        connect(&m_show, &scenario::Scenario::sequenceEditorRequested, this, [this] { compose(4); });
        editing->addWidget(startPage());
        const auto updateEditor = [this, editing] {
            editing->setCurrentIndex(m_show.currentTimeline() ? 0 : 1);
        };
        connect(&m_show, &scenario::Scenario::selectionChanged, editing, updateEditor);
        connect(&m_show, &scenario::Scenario::changed, editing, updateEditor);
        updateEditor();
        auto *live = new QStackedWidget;
        live->addWidget(runPage());
        auto *emptyLive = new QWidget;
        auto *intro = new QVBoxLayout(emptyLive);
        intro->addStretch();
        auto *message = new QLabel(tr("Nothing to play yet"));
        message->setObjectName("startTitle");
        intro->addWidget(message, 0, Qt::AlignCenter);
        auto *setup = new QPushButton(tr("Capture a preset in Setup"));
        auto *build = new QPushButton(tr("Compose a sequence"));
        for (auto *button : {setup, build}) intro->addWidget(button, 0, Qt::AlignCenter);
        intro->addStretch();
        connect(setup, &QPushButton::clicked, this, [this] { switchWorkspace(0); });
        connect(build, &QPushButton::clicked, this, [this] { compose(4); });
        live->addWidget(emptyLive);
        const auto updateLive = [this, live] {
            auto &seq = m_show.sequencer();
            bool ready = !m_show.timelines().empty() || !m_show.triggers().isEmpty();
            for (int i = 0; !ready && i < seq.count(); ++i) ready = !seq.sequence(i).steps.empty();
            live->setCurrentIndex(ready ? 0 : 1);
        };
        connect(&m_show, &scenario::Scenario::changed, live, updateLive);
        connect(&m_show.sequencer(), &pxs::Sequencer::changed, live, updateLive);
        updateLive();
        m_workspace->addWidget(live);
        setCentralWidget(m_workspace);
        createMenus();

        auto *bar = addToolBar(tr("Workspace"));
        bar->setObjectName("workspace-toolbar");
        bar->setMovable(false);
        auto *mark = new QLabel;
        mark->setPixmap(app::appIconPixmap(30));
        bar->addWidget(mark);
        auto *wordmark = new QLabel("Qlock");
        wordmark->setObjectName("wordmark");
        bar->addWidget(wordmark);
        const QStringList modes{tr("Setup"), tr("Compose"), tr("Live")};
        auto *group = new QActionGroup(this);
        for (int i = 0; i < modes.size(); ++i) {
            auto *action = bar->addAction(modes[i]);
            action->setCheckable(true);
            bar->widgetForAction(action)->setObjectName("mode");
            action->setShortcut(QKeySequence(int(Qt::CTRL) | (int(Qt::Key_1) + i)));
            group->addAction(action);
            m_modes.append(action);
            connect(action, &QAction::triggered, this, [this, i] { switchWorkspace(i); });
        }
        m_modes[0]->setChecked(true);
        bar->addSeparator();
        auto *outputs = bar->addAction(tr("Outputs on"));
        outputs->setObjectName("outputs");
        outputs->setCheckable(true);
        outputs->setChecked(m_show.outputsEnabled());
        outputs->setToolTip(tr("Send what the show plays to the devices. Off, the show runs the same and nothing leaves."));
        connect(outputs, &QAction::triggered, this, [this, outputs](bool on) {
            m_show.switchOutputs(this, on);
            outputs->setChecked(m_show.outputsEnabled()); // refused: as it was
        });
        connect(&m_show, &scenario::Scenario::outputsChanged, outputs, &QAction::setChecked);
        auto *stop = bar->addAction(tr("Stop all"));
        bar->widgetForAction(stop)->setObjectName("panic");
        connect(stop, &QAction::triggered, this,
                [this] { m_show.stopAll(m_show.sequencer()); });
        auto *spacer = new QWidget(bar);
        spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        bar->addWidget(spacer);
        m_status = new QLabel(bar);
        m_status->setObjectName("status");
        bar->addWidget(m_status);
        connect(&m_show, &scenario::Scenario::outputsChanged, this, &Workspace::updateStatus);
        updateStatus();

        bar->addSeparator();
        m_devices = addPanel("devices", false, false);
        connect(&m_show, &scenario::Scenario::deviceManagerRequested, this, [this] {
            m_devices->show();
            m_devices->raise();
        });
        m_trace = addPanel("trace", false, false);
        auto *panelButtons = new QWidget(bar);
        auto *buttons = new QHBoxLayout(panelButtons);
        buttons->setContentsMargins(0, 0, 0, 0);
        for (auto *dock : {m_devices, m_trace}) {
            auto *button = new QToolButton(panelButtons);
            button->setDefaultAction(dock->toggleViewAction());
            buttons->addWidget(button);
        }
        m_panelButtons = bar->addWidget(panelButtons);
        auto *compact = new QToolButton(bar);
        compact->setText(tr("Panels"));
        compact->setMenu(m_panels);
        compact->setPopupMode(QToolButton::InstantPopup);
        m_compactPanels = bar->addWidget(compact);
        m_compactPanels->setVisible(false);
        for (const auto &kind : m_settings.value("extraPanels").toStringList())
            if (panelKinds().contains(kind)) addPanel(kind, false, true);
        restoreGeometry(m_settings.value("geometry").toByteArray());
        applyWorkspace(0);
    }

    ~Workspace() override { m_context.history.setStack(nullptr); }
    void compose(int tab)
    {
        switchWorkspace(1);
        m_rail->setCurrent(tab);
    }
    void selectWorkspace(int index) { switchWorkspace(qBound(0, index, m_workspace->count() - 1)); }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QMainWindow::resizeEvent(event);
        if (m_rail) m_rail->setCompact(height() < 620);
        if (!m_compactPanels) return;
        const bool compact = width() < 1220;
        m_panelButtons->setVisible(!compact);
        m_compactPanels->setVisible(compact);
    }

    void closeEvent(QCloseEvent *event) override
    {
        m_settings.setValue("geometry", saveGeometry());
        m_settings.setValue("extraPanels", m_extraPanels);
        saveWorkspace();
        m_settings.setValue(autosaveKey, project().toJson(QJsonDocument::Compact));
        QMainWindow::closeEvent(event);
    }

private:
    QWidget *runPage()
    {
        auto *page = new QWidget;
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(14, 14, 14, 14);
        auto *transport = new QHBoxLayout;
        auto *sequence = new QComboBox;
        sequence->setMinimumWidth(170);
        sequence->setPlaceholderText(tr("No cue list"));
        auto *next = new QLabel;
        next->setObjectName("nextCue");
        next->setTextFormat(Qt::PlainText);
        next->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        auto *back = new QPushButton(tr("Go back"));
        auto *go = new QPushButton(tr("GO"));
        go->setObjectName("runGo");
        transport->addWidget(sequence);
        transport->addWidget(next, 1);
        transport->addWidget(back);
        transport->addWidget(go);
        layout->addLayout(transport);
        auto *split = new QSplitter(Qt::Vertical);
        auto *score = m_show.scoreView(true);
        split->addWidget(score);
        auto *details = new QCheckBox(tr("Show score"));
        details->setObjectName("showScore");
        transport->insertWidget(2, details);
        score->hide();
        connect(details, &QCheckBox::toggled, score, &QWidget::setVisible);
        split->addWidget(m_show.activityView(page, false));
        split->setSizes({340, 420});
        layout->addWidget(split, 1);
        auto &cues = m_show.sequencer();
        const auto refresh = [=, &cues, this] {
            const QSignalBlocker block(sequence);
            sequence->setCurrentIndex(cues.current());
            const int index = cues.next();
            const auto &list = cues.sequence(cues.current());
            const bool available = index >= 0 && index < int(list.steps.size());
            const bool held = available && !m_show.permits(list.steps[index].control);
            go->setEnabled(available && !held);
            go->setText(held ? tr("HOLD") : tr("GO"));
            back->setEnabled(cues.previous() >= 0);
            QString title = list.steps.empty() ? tr("Add cues in Compose → Sequence") : tr("End of cue list");
            if (available) {
                const auto &cue = list.steps[index];
                const auto description = m_show.cueName(cue, index);
                title = tr("Next  ·  %1   %2").arg(index + 1).arg(description);
                if (held) title += "    ·    " + m_show.waitingFor(cue.control);
            }
            next->setText(title);
            next->setToolTip(title);
        };
        const auto rebuild = [=, &cues] {
            const QSignalBlocker block(sequence);
            sequence->setEnabled(cues.count() > 0);
            sequence->clear();
            for (int i = 0; i < cues.count(); ++i)
                sequence->addItem(QString::fromStdString(cues.sequence(i).name));
            refresh();
        };
        auto *poll = new QTimer(page);
        connect(poll, &QTimer::timeout, page, [page, refresh] { if (page->isVisible()) refresh(); });
        poll->start(100);
        connect(&cues, &pxs::Sequencer::changed, page, rebuild);
        connect(&cues, &pxs::Sequencer::positionChanged, page, refresh);
        connect(sequence, &QComboBox::activated, page, [&cues, refresh](int index) {
            cues.setCurrent(index);
            refresh();
        });
        connect(go, &QPushButton::clicked, page, [&cues] { cues.go(); });
        connect(back, &QPushButton::clicked, page, [&cues] { cues.back(); });
        rebuild();
        return page;
    }

    QWidget *startPage()
    {
        auto *page = new QWidget;
        auto *center = new QVBoxLayout(page);
        auto *card = new QWidget;
        center->addWidget(card, 0, Qt::AlignCenter);
        auto *layout = new QGridLayout(card);
        layout->setHorizontalSpacing(28);
        layout->setVerticalSpacing(12);
        auto *title = new QLabel(tr("Compose"));
        title->setObjectName("startTitle");
        layout->addWidget(title, 0, 0);
        auto *examples = new QLabel(tr("Explore"));
        examples->setObjectName("startTitle");
        layout->addWidget(examples, 0, 1);
        const auto action = [card, layout](int row, int column, const QString &name, const QString &hint) {
            auto *button = new QPushButton(name, card);
            button->setObjectName("startAction");
            button->setMinimumWidth(270);
            layout->addWidget(button, row * 2 + 1, column);
            auto *detail = new QLabel(hint, card);
            detail->setObjectName("hint");
            detail->setWordWrap(true);
            detail->setMaximumWidth(310);
            layout->addWidget(detail, row * 2 + 2, column, Qt::AlignTop);
            return button;
        };
        connect(action(0, 0, tr("Create a timeline"), tr("Animate a parameter or schedule events.")),
                &QPushButton::clicked, this, [this] {
            const auto name = QInputDialog::getText(this, tr("New timeline"), tr("Name")).trimmed();
            if (!name.isEmpty()) m_show.addTimeline(name);
        });
        connect(action(1, 0, tr("Start from a preset"), tr("In Setup, select a preset and add a cue or create a timeline.")),
                &QPushButton::clicked, this, [this] { switchWorkspace(0); });
        connect(action(2, 0, tr("Build a rule"), tr("Choose an input and the action it triggers.")),
                &QPushButton::clicked, this, [this] {
            compose(1);
            m_show.editRule(this, -1);
        });
        connect(action(0, 1, tr("Open project…"), tr("Resume a saved .qlock show with its outputs off.")),
                &QPushButton::clicked, this, &Workspace::chooseProject);
        connect(action(1, 1, tr("Presence sensor demo"), tr("Trigger three passes over a looping background.")),
                &QPushButton::clicked, this, &Workspace::openDemo);
        connect(action(2, 1, tr("Krumb example"), tr("Control grain position, density and pitch over OSCQuery.")),
                &QPushButton::clicked, this, &Workspace::openKrumbDemo);
        return page;
    }

    void chooseProject()
    {
        openProject(QFileDialog::getOpenFileName(this, tr("Open Qlock project"), {}, tr("Qlock projects (*.qlock)")));
    }

    void openKrumbDemo()
    {
        bool accepted;
        const auto text = QInputDialog::getText(this, tr("Krumb OSCQuery"),
            tr("Enter the OSCQuery host and port shown by Krumb, for example 127.0.0.1:49152."),
            QLineEdit::Normal, m_settings.value("krumbEndpoint").toString(), &accepted).trimmed();
        if (!accepted) return;
        const QUrl endpoint(text.contains("://") ? text : QStringLiteral("http://") + text, QUrl::StrictMode);
        if (!endpoint.isValid() || endpoint.scheme() != "http" || endpoint.host().isEmpty()
            || endpoint.port() <= 0 || !endpoint.userInfo().isEmpty()
            || (!endpoint.path().isEmpty() && endpoint.path() != "/") || endpoint.hasQuery() || endpoint.hasFragment()) {
            QMessageBox::warning(this, tr("Krumb OSCQuery"), tr("Enter an OSCQuery host and port."));
            return;
        }
        if (!canReplace() || !loadProject(m_empty, m_show)) return;
        krumbDemo(m_show, endpoint.host(), quint16(endpoint.port()));
        m_settings.setValue("krumbEndpoint", text);
        m_undo.clear();
        remember({});
        compose(5);
    }

    void openDemo()
    {
        if (!canReplace() || !loadProject(m_empty, m_show)) return;
        demo(m_show);
        m_undo.clear();
        remember({});
        compose(3);
    }

    QJsonDocument project() const
    {
        return QJsonDocument(QJsonObject{{"format", projectFormat}, {"devices", m_context.devices.toJson()},
                                         {"show", m_show.toJson()}});
    }

    void remember(const QString &path)
    {
        m_path = path;
        m_saved = project();
        if (!path.isEmpty()) m_menu->addRecentFile(path);
        setWindowTitle((path.isEmpty() ? tr("Untitled") : QFileInfo(path).completeBaseName()) + " — " + qApp->applicationDisplayName());
    }

    bool save(QString path)
    {
        if (path.isEmpty()) {
            path = QFileDialog::getSaveFileName(this, tr("Save Qlock project"), m_path, tr("Qlock projects (*.qlock)"));
            if (path.isEmpty()) return false;
            if (!path.endsWith(".qlock", Qt::CaseInsensitive)) path += ".qlock";
        }
        QSaveFile output(path);
        const auto bytes = project().toJson();
        if (!output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size() || !output.commit()) {
            QMessageBox::warning(this, tr("Save project"), output.errorString());
            return false;
        }
        remember(path);
        return true;
    }

    bool canReplace()
    {
        if (project() == m_saved) return true;
        const auto choice = QMessageBox::question(this, tr("Qlock"), tr("Save changes before continuing?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        return choice == QMessageBox::Discard || (choice == QMessageBox::Save && save(m_path));
    }

    void openProject(const QString &path)
    {
        if (path.isEmpty() || !canReplace()) return;
        QFile input(path);
        if (!input.open(QIODevice::ReadOnly) || input.size() > 64 * 1024 * 1024
            || !loadProject(QJsonDocument::fromJson(input.readAll()).object(), m_show)) {
            QMessageBox::warning(this, tr("Open project"), tr("Cannot open this file. This version requires a %1 project.").arg(projectFormat));
            return;
        }
        m_undo.clear();
        remember(path);
        switchWorkspace(0);
    }

    void createMenus()
    {
        m_menu = new pxs::AppMenu({"Qlock", "PixelStereo/Qlock", qApp->applicationVersion()}, menuBar(), this);
        m_menu->setDocumentOpen(true);
        auto *about = m_menu->appMenu()->addAction(tr("About Qlock"), this, [this] {
            QMessageBox box(this);
            box.setWindowTitle(tr("About Qlock"));
            box.setIconPixmap(app::appIconPixmap(128));
            box.setText(tr("<b>Qlock %1</b>").arg(qApp->applicationVersion()));
            box.setInformativeText(tr("Compose and play audiovisual scenarios on a time base: timelines, cues, "
                                      "presets and sensors.\n\nPixelStereo · github.com/PixelStereo/Qlock"));
            box.exec();
        });
        about->setMenuRole(QAction::AboutRole);
        connect(m_menu->fileMenu()->addAction(tr("Open demo")), &QAction::triggered, this, &Workspace::openDemo);
        connect(m_menu->fileMenu()->addAction(tr("Open Krumb example")), &QAction::triggered, this, &Workspace::openKrumbDemo);
        connect(m_menu, &pxs::AppMenu::newRequested, this, [this] {
            if (!canReplace() || !loadProject(m_empty, m_show)) return;
            m_undo.clear();
            remember({});
            switchWorkspace(0);
        });
        connect(m_menu, &pxs::AppMenu::openRequested, this, &Workspace::chooseProject);
        connect(m_menu, &pxs::AppMenu::openRecentRequested, this, &Workspace::openProject);
        connect(m_menu, &pxs::AppMenu::saveRequested, this, [this] { save(m_path); });
        connect(m_menu, &pxs::AppMenu::saveAsRequested, this, [this] { save({}); });
        connect(m_menu, &pxs::AppMenu::closeRequested, this, &Workspace::close);
        connect(m_menu, &pxs::AppMenu::settingsRequested, this, [this] {
            QDialog dialog(this);
            dialog.setWindowTitle(tr("Qlock Settings"));
            QVBoxLayout layout(&dialog);
            QCheckBox discover(tr("Discover OSCQuery servers at startup"));
            discover.setChecked(m_settings.value("discover", true).toBool());
            QCheckBox restore(tr("Restore the last session at startup"));
            restore.setChecked(m_settings.value("restore", true).toBool());
            layout.addWidget(&discover);
            layout.addWidget(&restore);
            QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
            layout.addWidget(&buttons);
            connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
            connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
            if (dialog.exec() == QDialog::Accepted) {
                m_settings.setValue("discover", discover.isChecked());
                m_settings.setValue("restore", restore.isChecked());
            }
        });
        auto *edit = menuBar()->addMenu(tr("Edit"));
        auto *undo = m_undo.createUndoAction(this, tr("Undo"));
        auto *redo = m_undo.createRedoAction(this, tr("Redo"));
        undo->setShortcut(QKeySequence::Undo);
        redo->setShortcut(QKeySequence::Redo);
        edit->addActions({undo, redo});

        m_panels = menuBar()->addMenu(tr("Panels"));
        for (const auto &kind : panelKinds()) {
            connect(m_panels->addAction(tr("New %1 panel").arg(panelTitle(kind))), &QAction::triggered, this,
                    [this, kind] { addPanel(kind, true, true); });
        }
        m_panels->addSeparator();
        connect(m_panels->addAction(tr("Reset current layout")), &QAction::triggered, this, [this] {
            defaultLayout(m_workspace->currentIndex());
        });
        auto *full = m_panels->addAction(tr("Full screen"));
        full->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F));
        connect(full, &QAction::triggered, this, [this] { isFullScreen() ? showNormal() : showFullScreen(); });
        m_panels->addSeparator();
    }

    static QStringList panelKinds() { return {"devices", "trace", "timelines", "variables", "sequences"}; }

    static QString panelTitle(const QString &kind)
    {
        if (kind == "devices") return tr("Device Manager");
        if (kind == "timelines") return tr("Timelines");
        if (kind == "variables") return tr("Variables");
        if (kind == "sequences") return tr("Sequences");
        return tr("Rehearsal");
    }

    QDockWidget *addPanel(const QString &kind, bool floating, bool extra)
    {
        auto *dock = new QDockWidget(panelTitle(kind), this);
        dock->setObjectName(kind + QString::number(++m_panelCount));
        const auto scrollable = [](QWidget *content) {
            auto *scroll = new QScrollArea;
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidgetResizable(true);
            scroll->setWidget(content);
            return scroll;
        };
        if (kind == "devices") {
            auto *rail = new dm::Manager(m_context, dock);
            rail->setCompact(true);
            rail->addPage(dm::pages::osc(m_context));
            rail->addPage(dm::pages::oscQuery(m_context));
            rail->addPage(dm::pages::midi(m_context));
            rail->addPage(dm::pages::dmx(m_context));
            rail->addPage(dm::pages::fixtures(m_context));
            rail->addPage(dm::pages::ports(m_context));
            dock->setWidget(scrollable(rail));
        } else if (kind == "variables") {
            dock->setWidget(scrollable(m_show.variablesView()));
        } else if (kind == "sequences") {
            dock->setWidget(scrollable(m_show.sequenceEditor(&m_undo)));
        } else {
            QTabWidget *tabs = kind == "trace" ? new RehearsalTabs(dock) : new QTabWidget(dock);
            tabs->setObjectName("panelTabs");
            tabs->setDocumentMode(true);
            tabs->setUsesScrollButtons(true);
            if (kind == "timelines") {
                tabs->addTab(scrollable(m_show.timelineList(&m_undo)), tr("All timelines"));
                tabs->addTab(scrollable(m_show.timelineEditor(&m_undo)), tr("Editor"));
            } else {
                tabs->addTab(scrollable(m_show.eventView()), tr("Events"));
                tabs->addTab(scrollable(m_show.traceView()), tr("Trace"));
            }
            dock->setWidget(tabs);
        }
        dock->setMinimumWidth(kind == "devices" ? 270 : 220);
        addDockWidget(kind == "trace" ? Qt::BottomDockWidgetArea : Qt::LeftDockWidgetArea, dock);
        m_panels->addAction(dock->toggleViewAction());
        if (extra) m_extraPanels.append(kind);
        if (floating) {
            dock->setFloating(true);
            dock->resize(kind == "timelines" || kind == "sequences" ? QSize(960, 560) : QSize(580, 360));
            dock->show();
        }
        return dock;
    }

    void saveWorkspace()
    {
        const int index = m_workspace->currentIndex();
        m_settings.setValue(QString("studioLayout/%1").arg(index), saveState());
        for (auto *dock : findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly)) {
            const auto key = QString("studioPages/%1/%2").arg(index).arg(dock->objectName());
            if (auto *tabs = dock->findChild<QTabWidget *>("panelTabs"))
                m_settings.setValue(key, tabs->currentIndex());
            else if (auto *manager = dock->findChild<dm::Manager *>())
                m_settings.setValue(key, manager->rail().current());
        }
    }

    void applyWorkspace(int index)
    {
        m_workspace->setCurrentIndex(index);
        m_modes[index]->setChecked(true);
        if (!restoreState(m_settings.value(QString("studioLayout/%1").arg(index)).toByteArray())) {
            defaultLayout(index);
            return;
        }
        for (auto *dock : findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly)) {
            const auto key = QString("studioPages/%1/%2").arg(index).arg(dock->objectName());
            const int page = m_settings.value(key, 0).toInt();
            if (auto *tabs = dock->findChild<QTabWidget *>("panelTabs"))
                tabs->setCurrentIndex(qBound(0, page, tabs->count() - 1));
            else if (auto *manager = dock->findChild<dm::Manager *>())
                manager->showPage(qBound(0, page, manager->pageCount() - 1));
        }
    }

    void defaultLayout(int index)
    {
        for (auto *dock : findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly)) dock->hide();
        for (auto *dock : {m_devices, m_trace}) dock->setFloating(false);
        addDockWidget(Qt::LeftDockWidgetArea, m_devices);
        addDockWidget(Qt::BottomDockWidgetArea, m_trace);
        static_cast<QTabWidget *>(m_trace->widget())->setCurrentIndex(0);
        if (index == 1) m_rail->setCurrent(0);
    }

    void switchWorkspace(int index)
    {
        if (m_workspace->currentIndex() == index) return;
        saveWorkspace();
        applyWorkspace(index);
    }

    void updateStatus()
    {
        m_status->setText(m_show.outputsEnabled() ? tr("●  LIVE OUTPUTS") : tr("OUTPUTS OFF"));
        m_status->setStyleSheet(pxs::resolve(m_show.outputsEnabled() ? "color:@live;" : "color:@warn;", pxs::current()));
    }

public:
    static bool loadProject(const QJsonObject &object, scenario::Scenario &show)
    {
        if (object["format"] != projectFormat || !object["devices"].isObject() || !object["show"].isObject()) return false;
        const auto deviceState = object["devices"].toObject();
        pxs::core::device::Registry validation;
        if (!validation.fromJson(QJsonDocument(deviceState).toJson(QJsonDocument::Compact).toStdString())) return false;
        return show.fromJson(object["show"].toObject(), [&] {
            show.setOutputsEnabled(false);
            return show.context().devices.fromJson(deviceState);
        });
    }

private:
    scenario::Scenario &m_show;
    dm::Context &m_context;
    QJsonObject m_empty;
    QJsonDocument m_saved;
    QString m_path;
    pxs::AppMenu *m_menu = nullptr;
    QSettings m_settings;
    QUndoStack m_undo;
    dm::IconRail *m_rail = nullptr;
    QStackedWidget *m_workspace = nullptr;
    QMenu *m_panels = nullptr;
    QAction *m_panelButtons = nullptr, *m_compactPanels = nullptr;
    QDockWidget *m_devices = nullptr, *m_trace = nullptr;
    QLabel *m_status = nullptr;
    QList<QAction *> m_modes;
    QStringList m_extraPanels;
    int m_panelCount = 0;
};

static void demo(scenario::Scenario &show)
{
    using namespace pxs::devices;
    auto &devices = show.context().devices;
    const auto portIn = devices.addEndpoint({.name = "Sensor input", .host = "127.0.0.1", .port = 9000});
    const auto portOut = devices.addEndpoint({.name = "Local monitor", .host = "127.0.0.1", .port = 9001});
    const auto sensor = devices.add(Device{.name = "Presence sensor", .addresses = {{"/presence"}},
                                          .patches = {{portIn, Direction::In}}});
    const auto output = devices.add(Device{.name = "Stage", .addresses = {{"/ambient"}, {"/welcome"}, {"/video"}, {"/atmosphere"}, {"/texture"}},
                                           .patches = {{portOut, Direction::Out}}});
    const auto make = [&](const QString &name, const std::string &path, double duration, int repeat) {
        const auto id = show.addTimeline(name);
        auto a = *show.animation(id);
        a.duration = duration;
        a.loop = repeat == 1 ? tl::Loop::Once : tl::Loop::Loop;
        a.repeat = repeat == 1 ? 0 : repeat;
        auto &track = a.tracks.emplace_back();
        track.name = name.toStdString();
        track.holder = output;
        track.path = path;
        for (const auto &[t, value] : {std::pair{0.0, 0.1}, std::pair{duration * 0.4, 0.85},
                                      std::pair{duration * 0.7, 0.55}, std::pair{duration, 0.1}}) {
            auto &key = track.keys.emplace_back();
            key.t = t;
            key.v = value;
        }
        show.setAnimation(id, a);
        return id;
    };
    const auto ambient = make("Ambiance", "/ambient", 10, 0);
    auto composition = *show.animation(ambient);
    for (const auto &path : {"/atmosphere", "/texture"}) {
        auto track = composition.tracks.front();
        track.path = path;
        track.name = path + 1;
        for (auto &key : track.keys) key.v = 1.0 - key.v * (composition.tracks.size() == 1 ? 0.6 : 0.9);
        composition.tracks.push_back(std::move(track));
    }
    show.setAnimation(ambient, composition);
    const auto welcome = make("Accueil", "/welcome", 3, 3);
    const auto video = make("Projection", "/video", 28, 1);
    const auto settle = make("Retour au calme", "/welcome", 4, 1);
    show.setCurrentTimeline(ambient);
    show.saveVariable({.name = "Présence", .source = {sensor, "/presence"}, .mapping = true, .inputHigh = 127});
    const scenario::Address presence{scenario::VariableHolder, QString::number(show.variables().first().id)};
    show.setTriggers({{.name = "Présence détectée", .source = presence, .timeline = welcome},
                      {.name = "Accueil terminé", .timeline = settle, .completed = welcome,
                       .graphPosition = QPointF(814, 102)}});
    show.setTimelinePosition(ambient, {540, 0});
    show.setTimelinePosition(welcome, {540, 102});
    show.setTimelinePosition(video, {540, 204});
    show.setTimelinePosition(settle, {1088, 102});
    show.setPresets({{"Noir", scenario::Preset::Scope::Custom, {{{output, "/ambient"}, 0}}},
                     {"Plein feu", scenario::Preset::Scope::Custom, {{{output, "/welcome"}, 1}}}});

    pxs::Sequencer::Sequence sequence;
    sequence.name = "Conduite";
    sequence.tracking = false;
    pxs::Sequencer::Step opening;
    opening.description = "Ambiance + Projection";
    opening.actions = {{.description = "Ambiance", .timeline = ambient},
                       {.description = "Projection", .timeline = video}};
    sequence.steps = {opening, {.description = "Accueil", .timeline = welcome},
                      {.description = "Noir", .preset = show.presets().at(0).id}};
    show.sequencer().add(sequence);
}

static void krumbDemo(scenario::Scenario &show, const QString &host, quint16 port)
{
    using namespace pxs::devices;
    auto &devices = show.context().devices;
    const auto krumb = devices.addOscQuery(host, port);
    const auto input = devices.addEndpoint({.name = "Krumb example control", .host = "127.0.0.1", .port = 9010});
    const auto controller = devices.add(Device{.name = "Krumb example controller",
        .addresses = {{"/qlock/energy"}, {"/qlock/accent"}, {"/qlock/hold"}, {"/qlock/enable"}, {"/qlock/mix"}, {"/qlock/pulse"}}, .patches = {{input, Direction::In}}});
    show.saveVariable({.name = "Energy", .source = {controller, "/qlock/energy"}, .mapping = true,
                       .inputHigh = 127, .outputHigh = 12, .smoothing = 140});
    show.saveVariable({.name = "Accent", .source = {controller, "/qlock/accent"}, .mapping = true,
                       .inputHigh = 127});
    show.saveVariable({.name = "Grip", .source = {controller, "/qlock/hold"}});
    show.saveVariable({.name = "Enable", .source = {controller, "/qlock/enable"}});
    show.saveVariable({.name = "Mix", .source = {controller, "/qlock/mix"}});
    show.saveVariable({.name = "Pulse", .source = {controller, "/qlock/pulse"}});
    const auto variable = [&show](int index) {
        return scenario::Address{scenario::VariableHolder, QString::number(show.variables().at(index).id)};
    };
    const auto make = [&](const QString &name, const std::string &path, double duration,
                          std::initializer_list<std::pair<double, double>> points) {
        const auto id = show.addTimeline(name);
        auto animation = *show.animation(id);
        animation.duration = duration;
        auto &track = animation.tracks.emplace_back();
        track.name = name.toStdString();
        track.holder = krumb;
        track.path = path;
        for (const auto &[time, value] : points) {
            auto &key = track.keys.emplace_back();
            key.t = time;
            key.v = value;
        }
        show.setAnimation(id, animation);
        return id;
    };
    const auto drift = make("Position drift", "/grain/position", 12, {{0, 0.2}, {6, 0.75}, {12, 0.2}});
    const auto accent = make("Octave accent", "/pitch/pitch", 3, {{0, 1}, {0.6, 2}, {3, 1}});
    const auto spread = make("Open field", "/output/spread", 4, {{0, 0}, {2, .95}, {4, .1}});
    const auto grain = make("Grain bloom", "/grain/duration", 6, {{0, .04}, {3, .25}, {6, .06}});
    const auto scan = make("Window scan", "/window/x", 8, {{0, .15}, {4, .8}, {8, .15}});
    const auto scatter = make("Scatter", "/grain/position", 2, {{0, .15}, {.4, .9}, {2, .2}});
    show.setTimelinePosition(drift, {540, 0});
    show.setTimelinePosition(accent, {540, 110});
    show.setCurrentTimeline(drift);
    show.setTriggers({{.name = "Energy sets density", .source = variable(0), .target = {krumb, "/play/density"}},
                      {.name = "Accent crosses 0.65", .source = variable(1), .timeline = accent}});
    show.setPresets({
        {"Quiet texture", scenario::Preset::Scope::Custom, {{{krumb, "/output/gain"}, 0.08},
            {{krumb, "/play/density"}, 4}, {{krumb, "/pitch/pitch"}, 1}, {{krumb, "/play/continuous"}, 1}}},
        {"Mute", scenario::Preset::Scope::Custom, {{{krumb, "/output/gain"}, 0}, {{krumb, "/play/continuous"}, 0}}}
    });

    pxs::Sequencer::Sequence sequence;
    sequence.name = "Krumb · Texture and accent";
    sequence.tracking = false;
    sequence.steps = {
        {.description = "Prepare quiet texture", .preset = show.presets().at(0).id},
        {.description = "Loop position drift", .timeline = drift, .loop = tl::Loop::Loop},
        {.description = "Play octave accent", .timeline = accent, .loop = tl::Loop::Once},
        {.description = "Stop and mute", .actions = {
            {.description = "Stop position drift", .timeline = drift, .action = tl::Action::Stop},
            {.description = "Stop accent", .timeline = accent, .action = tl::Action::Stop},
            {.description = "Mute Krumb", .preset = show.presets().at(1).id}}}
    };
    auto ending = sequence.steps.back();
    sequence.steps.pop_back();
    auto rules = show.triggers();
    const quint64 voices[] = {spread, grain, scan};
    const QStringList acts{"Arrival", "Fragments", "Suspension", "Surge", "Return"};
    const QStringList groups{"Seed", "Build", "Lift", "Release"};
    for (auto id : {spread, grain, scan, scatter})
        ending.actions.push_back({.timeline = id, .action = tl::Action::Stop});
    for (int i = 3; i < 99; ++i) {
        const auto voice = voices[(i + i / 5) % 3];
        const int pair = (i - 3) / 2;
        auto &step = sequence.steps.emplace_back();
        step.description = show.animation(voice)->name;
        step.timeline = voice;
        step.loop = tl::Loop::Once;
        step.scene = QString("P%1").arg(pair + 1, 2, 10, QChar('0')).toStdString();
        if (i % 5 == 3) step.control.holds[2] = show.variables()[2].id;
        if (i % 3 != 1) {
            step.control.weight = show.variables()[4].id;
            step.control.depth = .25 * (1 + i % 4);
        }
        if (i % 2) {
            const auto response = pair % 2 ? scatter : accent;
            const auto threshold = .25 + .1 * (pair % 6);
            rules.append({.name = QString("%1 · %2").arg(QString::fromStdString(step.scene),
                QString::fromStdString(show.animation(response)->name)), .source = variable(5),
                .timeline = response, .threshold = threshold, .debounce = 0, .retrigger = scenario::Trigger::Retrigger::Restart,
                .scene = QString::fromStdString(step.scene)});
        }
    }
    sequence.steps.push_back(std::move(ending));
    for (int i = 0; i < 100; ++i) {
        auto &step = sequence.steps[i];
        step.section = acts[i / 20].toStdString();
        step.group = groups[i / 5 % 4].toStdString();
    }
    using Mode = pxs::core::sequence::CueRelease::Mode;
    sequence.steps[8].control.release.mode = Mode::Pause;
    sequence.steps[13].control.release = {Mode::Fade, .8};
    sequence.steps[18].control.release = {Mode::Preset, 1, 2};
    sequence.assignHold(40, 41, 0, show.variables()[3].id);
    for (int i = 10; i < 100; i += 20) sequence.assignHold(i, i + 1, 1, show.variables()[2].id);
    show.setTriggers(rules);
    show.sequencer().setCurrent(show.sequencer().add(std::move(sequence)));
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationVersion(QLOCK_VERSION);
    app.setApplicationName("Qlock");
    app.setApplicationDisplayName(QLOCK_NAME);
    app.setOrganizationName("PixelStereo");
    app.setWindowIcon(app::appIcon());
    const auto arguments = app.arguments();
    const bool test = arguments.contains("--smoke-test");
    const int preview = arguments.indexOf("--preview");
    std::optional<QTemporaryDir> isolatedSettings;
    if (test || preview >= 0) {
        if (!isolatedSettings.emplace().isValid()) return 1;
        app.setOrganizationName("QlockPreview");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, isolatedSettings->path());
    }
    auto palette = pxs::graphite();
    palette.link = QColor("#8ddcc8");
    palette.live = QColor("#74e1bc");
    palette.secondaryAccent = QColor("#b6a4ed");
    palette.warn = QColor("#e6bc74");
    pxs::apply(app, palette, R"(
        QToolBar { padding: 4px; spacing: 5px; border: 0; background: @alternate; }
        QLabel#wordmark { font-weight: 750; font-size: 19px; padding: 2px 14px 2px 8px; }
        QToolButton#mode { padding: 6px 12px; font-weight: 600; }
        QToolButton#mode:checked { background: @link; color: #102a24; border-color: @link; }
        QToolButton#panic { color: #ffaaa5; border-color: #784b4c; padding: 6px 12px; }
        QToolButton#panic:hover { background: #663535; color: white; }
        QLabel#nextCue { font-size: 17px; font-weight: 650; padding: 0 16px; }
        QPushButton#runGo { padding: 10px 38px; font-size: 16px; font-weight: 700; }
        QPushButton#runGo:enabled { background: @warn; color: #24211a; }
        QLabel#hint { color: @muted; padding: 0 4px 12px; }
        QPushButton#startAction:hover { background: #304941; }
        QLabel#startTitle { font-size: 24px; font-weight: 700; padding-bottom: 14px; }
        QPushButton#startAction { text-align: left; padding: 10px 14px; font-weight: 650; border-left: 3px solid @link; }
        QLabel#status { font-size: 10px; font-weight: 700; padding: 0 12px; }
        QDockWidget::title { background: @alternate; padding: 6px 10px; font-weight: 650; }
        QTabWidget#panelTabs QTabBar::tab { padding: 6px 10px; border: 0; border-bottom: 2px solid transparent; }
        QTabWidget#panelTabs QTabBar::tab:selected { border-bottom-color: @link; color: @link; }
        QMainWindow::separator { width: 5px; height: 5px; background: @alternate; }
        QMainWindow::separator:hover { background: @link; }
        QHeaderView::section { padding: 5px 8px; }
        QListWidget#timelineBrowser::item { padding: 8px 10px; }
        QListWidget#timelineBrowser::item:selected { background: #294a44; color: @link; border-left: 3px solid @link; }
        QTableWidget#monitor QHeaderView::section, QTableWidget#playback QHeaderView::section {
            background: #303437; color: #e0e5e5; font-weight: 650; padding: 7px 10px;
        }
        QSplitter#activitySplit::handle { background: @alternate; }
        QSplitter#activitySplit::handle:hover { background: @link; }
        QPushButton#go { background: @warn; color: #24211a; font-weight: 750; padding: 5px 14px; }
        QPushButton#go:disabled { background: @button; color: @muted; }
        QTableWidget#playback QProgressBar { margin: 10px 10px; background: @button; border: 0; }
        QTableWidget#playback::item, QTableWidget#monitor::item { padding: 0 10px; }
        QTableWidget#playback, QTableWidget#monitor { font-size: 14px; }
        QProgressBar::chunk { background: @live; }
    )");

    pxs::core::net::Loop loop;
    pxs::LoopPump pump(loop);
    pxs::dmx::Sender dmx;
    pxs::devices::Devices devices(loop, "Qlock");
    devices.setDmxSender(&dmx);
    devices.setDmxStateSource([&dmx](quint64 id) { return dmx.state(id); });
    dm::Context context(devices, "Qlock");
    scenario::Scenario show(context);
    QObject::connect(&devices, &pxs::devices::Devices::dmxChanged, &app, [&] {
        if (show.outputsEnabled()) dmx.submit(devices.dmxUniverses());
    });
    const auto refreshDmx = [&] {
        if (!show.outputsEnabled()) { dmx.stop(); return; }
        dmx.setOutputs(devices.dmxOutputs());
        dmx.submit(devices.dmxUniverses());
    };
    QObject::connect(&devices, &pxs::devices::Devices::outputsChanged, &app, refreshDmx);
    QObject::connect(&show, &scenario::Scenario::outputsChanged, &app, refreshDmx);
    const QJsonObject empty{{"format", projectFormat}, {"devices", devices.toJson()}, {"show", show.toJson()}};
    const QSettings settings;
    if (test || (preview >= 0 && arguments.value(preview + 1) != "start"))
        demo(show);
    else if (preview < 0 && settings.value("restore", true).toBool())
        Workspace::loadProject(QJsonDocument::fromJson(settings.value(autosaveKey).toByteArray()).object(), show);
    Workspace workspace(show, empty);
    if (!test && preview < 0 && settings.value("discover", true).toBool())
        QTimer::singleShot(250, &devices, &pxs::devices::Devices::startDiscovery);
    if (preview >= 0 && preview + 2 < arguments.size()) {
        const bool score = arguments[preview + 1].startsWith("krumb");
        const bool causal = arguments[preview + 1] == "krumb-causal";
        const int page = score ? (arguments[preview + 1] == "krumb-live" || causal ? 2 : 1) : arguments[preview + 1].toInt();
        if (score) {
            Workspace::loadProject(empty, show);
            krumbDemo(show, "127.0.0.1", 1);
            show.simulate(show.variables()[4].source, .65);
            for (int n = 0; n < 3; ++n) show.sequencer().go();
            if (causal) {
                show.simulate(show.variables()[2].source, 1);
                show.simulate(show.variables()[5].source, .3);
                show.sequencer().go();
            }
        }
        workspace.selectWorkspace(page);
        if (score && page == 1) workspace.compose(5);
        if (causal) workspace.findChild<QCheckBox *>("showScore")->setChecked(true);
        workspace.show();
        if (causal)
            for (auto *button : workspace.findChildren<QPushButton *>("causalToggle"))
                if (button->isVisible()) button->click();
        if (!score && (page == 1 || page == 2)) {
            show.sequencer().go();
            show.startRecording();
            const auto source = show.variables().first().source;
            QTimer::singleShot(350, &app, [&, source] { show.simulate(source, 19); });
            QTimer::singleShot(650, &app, [&, source] { show.simulate(source, 44); });
            QTimer::singleShot(1000, &app, [&, source] { show.simulate(source, 127); });
            QTimer::singleShot(1450, &app, [&] { show.stopRecording(); });
        }
        QTimer::singleShot(causal ? 1400 : page == 1 || page == 2 ? 4100 : 450, &app, [&] {
            app.exit(workspace.grab().save(arguments[preview + 2]) ? 0 : 1);
        });
    } else if (test) {
        workspace.show();
#ifdef QLOCK_TESTS
        const auto liveTest = arguments.indexOf("--krumb-live-test");
        if (liveTest >= 0) {
            const auto port = arguments.value(liveTest + 1).toUShort();
            if (!port || !Workspace::loadProject(empty, show)) return 1;
            krumbDemo(show, "127.0.0.1", port);
            show.setOutputsEnabled(true);
            auto &seq = show.sequencer();
            auto id = seq.sequence(seq.current()).steps.at(13).timeline;
            const auto device = show.triggers().first().target.device;
            QUdpSocket sender;
            auto send = [&](QByteArray path, bool high) {
                path.append(QByteArray(4 - path.size() % 4, char(0)));
                path += QByteArray::fromHex(high ? "2c6600003f800000" : "2c66000000000000");
                sender.writeDatagram(path, QHostAddress::LocalHost, 9010);
            };
            auto spin = [](int ms) {
                QEventLoop loop;
                QTimer::singleShot(ms, &loop, &QEventLoop::quit);
                loop.exec();
            };
            double observed = 0;
            for (int i = 0; i < 80 && !devices.value(device, "/output/spread", &observed); ++i) spin(50);
            if (!devices.value(device, "/output/spread", &observed)) {
                qWarning() << "Krumb spread unavailable";
                return 1;
            }
            for (int row : {3, 8, 13, 18}) {
                send("/qlock/mix", true);
                send("/qlock/hold", true);
                spin(100);
                if (!seq.goTo(row)) { qWarning() << "Blocked" << row; return 1; }
                show.transport(id, tl::Action::Seek, 2);
                spin(180);
                if (row != 3) send("/qlock/hold", false);
                spin(row == 3 ? 800 : 120);
                if (row == 13) spin(900);
                const auto expected = row == 8 ? tl::State::Paused : tl::State::Stopped;
                if (show.animation(id)->state != expected) { qWarning() << "Transport mismatch" << row; return 1; }
                qInfo() << "Krumb cue" << row + 1 << "release OK";
                show.stopAll(seq);
                spin(150);
            }
            return 0;
        }
        if (arguments.contains("--preset-fades")) {
            if (!Workspace::loadProject(empty, show)) return 1;
            return testPresetFades(show, workspace, empty, arguments.value(arguments.indexOf("--preset-fades") + 1));
        }
        if (arguments.contains("--oscquery-load")) {
            if (!Workspace::loadProject(empty, show)) return 1;
            return runNamespaceTest(app, devices, show, workspace);
        }
#endif
        auto *pages = workspace.findChild<QStackedWidget *>("composition");
        if (!pages || pages->count() != 8) return 1;
        for (int i = 0; i < pages->count(); ++i) {
            workspace.compose(i);
            if (pages->currentIndex() != i) return 1;
        }
        workspace.selectWorkspace(0);
        workspace.selectWorkspace(1);
        if (pages->currentIndex() != 7) return 1;
        workspace.resize(1100, 720);
        workspace.selectWorkspace(2);
        workspace.selectWorkspace(1);
        // The outputs' button: on at once while nothing plays; while it plays it asks, and a refusal leaves it off
        auto *outputs = workspace.findChild<QAction *>("outputs");
        if (!outputs || outputs->isChecked()) return 1;
        outputs->trigger();
        if (!show.outputsEnabled() || !outputs->isChecked()) return 1;
        outputs->trigger();
        if (show.outputsEnabled() || outputs->isChecked()) return 1;
        const auto trigger = show.triggers().first();
        const auto background = show.currentTimeline();
        show.transport(background, tl::Action::Play);
        bool asked = false;
        QTimer::singleShot(0, &app, [&asked] {
            auto *question = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            asked = question;
            if (question) question->reject();
        });
        outputs->trigger();
        if (!asked || show.outputsEnabled() || outputs->isChecked()) return 1;
        show.simulate(show.variables().first().source, 32);
        const bool below = show.animation(trigger.timeline)->state == tl::State::Stopped
            && show.value(trigger.source) == 32.0 / 127;
        show.simulate(show.variables().first().source, 127);
        const bool parallel = show.animation(background)->state == tl::State::Playing
            && show.animation(trigger.timeline)->state == tl::State::Playing
            && show.animation(trigger.timeline)->repeat == 3;
        auto animation = *show.animation(background);
        auto &track = animation.tracks.emplace_back();
        track.name = "Variable target";
        track.holder = scenario::VariableHolder;
        track.path = trigger.source.path.toStdString();
        show.setAnimation(background, animation);
        auto sequence = show.sequencer().sequence(0);
        sequence.clockLayer = scenario::TimelineHolder;
        sequence.clockParam = std::to_string(trigger.timeline) + "/position";
        show.sequencer().setSequence(0, std::move(sequence));
        const auto stored = show.toJson();
        const bool roundTrip = show.fromJson(stored) && show.toJson() == stored;
        const bool preset = show.recall(0) && show.value(show.presets().first().entries.first().target) == 0;
        show.removeTimeline(trigger.timeline);
        const bool deleted = !show.animation(trigger.timeline) && show.timelines().size() == 3
            && show.triggers().isEmpty() && show.sequencer().sequence(0).steps[1].timeline == 0
            && show.sequencer().sequence(0).clockParam.empty();
        const bool blank = Workspace::loadProject(empty, show) && show.timelines().empty()
            && show.triggers().isEmpty() && show.variables().isEmpty() && !show.outputsEnabled();
        auto *runGo = workspace.findChild<QPushButton *>("runGo");
        const bool emptyTransport = runGo && !runGo->isEnabled();
        // A whole show can be made of preset recalls alone.
        const scenario::Address target{42, "/level"};
        show.setPresets({{"Low", scenario::Preset::Scope::Custom, {{target, 0.2}}},
                         {"High", scenario::Preset::Scope::Custom, {{target, 0.9}}}});
        show.appendPresetCue(0, nullptr);
        show.appendPresetCue(1, nullptr);
        show.appendPresetCue(0, nullptr);
        const auto presetShow = show.toJson();
        if (!show.fromJson(presetShow) || !show.timelines().empty()) return 1;
        workspace.selectWorkspace(2);
        for (double expected : {0.2, 0.9, 0.2}) {
            if (!runGo->isEnabled()) return 1;
            runGo->click();
            if (show.value(target) != expected) return 1;
        }
        if (!Workspace::loadProject(empty, show)) return 1;
        krumbDemo(show, "127.0.0.1", 1);
        const auto densityRule = show.triggers().first();
        const auto accentRule = show.triggers().at(1);
        const auto drift = show.currentTimeline();
        const auto example = show.toJson();
        const bool exampleRoundTrip = show.fromJson(example) && show.toJson() == example;
        auto &cues = show.sequencer();
        workspace.selectWorkspace(2);
        if (!emptyTransport || !runGo->isEnabled()) return 1;
        runGo->click();
        runGo->click();
        const bool sequenceStarted = cues.position() == 1
            && show.animation(drift)->state == tl::State::Playing;
        auto invalidProject = empty;
        invalidProject["show"] = QJsonObject{};
        const bool rejectedWithoutStopping = !Workspace::loadProject(invalidProject, show)
            && show.animation(drift)->state == tl::State::Playing && show.toJson() == example;
        show.simulate(show.variables().first().source, 127);
        show.simulate(show.variables().at(1).source, 127);
        const bool exampleResponds = show.value(densityRule.target) == 12
            && show.animation(accentRule.timeline)->state == tl::State::Playing;
        runGo->click();
        const auto &steps = cues.sequence(cues.current()).steps;
        if (steps.size() != 100 || show.triggers().size() != 50 || cues.go()) return 1;
        if (!show.waitingFor(steps[3].control).contains(show.variables()[2].name)) return 1;
        show.simulate(show.variables()[4].source, .5);
        if (cues.go()) return 1;
        show.simulate(show.variables()[2].source, 1);
        if (!show.waitingFor(steps[3].control).isEmpty()) return 1;
        if (!cues.go() || cues.position() != 3 || steps[3].control.factor(.5) != .5) return 1;
        show.simulate(show.variables()[2].source, 0);
        if (show.animation(steps[3].timeline)->state != tl::State::Stopped) return 1;
        show.simulate(show.variables()[2].source, 1);
        if (show.permits(steps[50].control) || !show.permits(steps[10].control)) return 1;
        show.simulate(show.variables()[3].source, 1);
        if (cues.sceneActive(cues.current())) return 1;
        for (int i = 4; i < 99; ++i) {
            if (!cues.go() || cues.position() != i || !cues.sceneActive(cues.current())) return 1;
            if (i == 6) {
                const auto duration = show.value({densityRule.target.device, "/grain/duration"});
                if (!duration || std::abs(*duration - .025) > 1e-6) {
                    qWarning() << "Expected weighted grain duration 0.025, got" << duration.value_or(-1);
                    return 1;
                }
            }
            const auto response = show.triggers()[2 + (i - 3) / 2];
            show.transport(response.timeline, tl::Action::Stop);
            show.simulate(show.variables()[5].source, 0);
            show.simulate(show.variables()[5].source, 1);
            if (show.animation(response.timeline)->state != tl::State::Playing) return 1;
        }
        runGo->click();
        const bool sequenceStopped = !runGo->isEnabled() && cues.position() == 99
            && show.animation(drift)->state == tl::State::Stopped
            && show.animation(accentRule.timeline)->state == tl::State::Stopped
            && show.value({densityRule.target.device, "/output/gain"}) == 0;
        const auto hold = show.variables()[2].source;
        const auto pauseId = steps[8].timeline;
        const auto spread = scenario::Address{densityRule.target.device, "/output/spread"};
        if (!cues.goTo(8)) return 1;
        show.transport(pauseId, tl::Action::Seek, 1);
        show.simulate(hold, 0);
        const auto pausedAt = show.animation(pauseId)->position();
        if (show.animation(pauseId)->state != tl::State::Paused || pausedAt <= 0) return 1;
        show.transport(pauseId, tl::Action::Play);
        show.simulate(hold, 1);
        if (show.animation(pauseId)->state != tl::State::Paused) return 1;
        show.transport(pauseId, tl::Action::Play);
        if (show.animation(pauseId)->state != tl::State::Playing || show.animation(pauseId)->position() != pausedAt) return 1;
        show.stopAll(cues);
        if (!show.recall(0) || !cues.goTo(18)) return 1;
        show.simulate(hold, 0);
        if (show.animation(steps[18].timeline)->state != tl::State::Stopped
            || show.value({densityRule.target.device, "/output/gain"}) != 0) return 1;
        show.simulate(hold, 1);
        if (!cues.goTo(13)) return 1;
        const auto fadeId = steps[13].timeline;
        show.transport(fadeId, tl::Action::Seek, 2);
        const double start = show.value(spread).value_or(0);
        if (start <= 0) return 1;
        show.simulate(hold, 0);
        const auto causes = show.causes(steps[13], true);
        if (causes.empty() || !causes.first().waiting || !causes.first().output.contains("0.8")) return 1;
        auto partial = std::make_shared<bool>(false);
        QTimer::singleShot(350, &app, [&show, spread, start, partial] {
            auto v = show.value(spread).value_or(-1);
            *partial = v > 0 && v < start;
        });
        QTimer::singleShot(1050, &app, [&app, &show, partial, spread, fadeId, ok = below && parallel && roundTrip && preset && deleted && blank
                && exampleRoundTrip && sequenceStarted && rejectedWithoutStopping && exampleResponds && sequenceStopped] {
            const bool faded = *partial && show.value(spread) == 0 && show.animation(fadeId)->state == tl::State::Stopped;
            app.exit(ok && faded ? 0 : 1);
        });
    } else {
        workspace.showMaximized();
    }
    return app.exec();
}

#include <pxs/AppMenu.h>
#include <pxs/LoopPump.h>
#include <pxs/Scenario.h>
#include <pxs/Theme.h>
#include <pxs/devicemanager/RailIcons.h>
#include <pxs/devicemanager/StandardPages.h>

#include <QtWidgets>
#include <QJsonDocument>
#include <QSaveFile>
#include "logo.hpp"
#ifdef QLOCK_TESTS
#include "../test/oscquery_load.h"
#endif

namespace dm = pxs::devicemanager;
namespace icons = pxs::devicemanager::railicons;
namespace scenario = pxs::scenario;
namespace tl = pxs::core::timeline;

static void demo(scenario::Scenario &show);
static void krumbDemo(scenario::Scenario &show, const QString &host, quint16 port);

class Workspace final : public QMainWindow
{
public:
    Workspace(scenario::Scenario &show, QJsonObject empty)
        : m_show(show), m_context(show.context()), m_empty(std::move(empty))
    {
        m_context.history.setStack(&m_undo);
        resize(1510, 900);
        setDockOptions(AllowNestedDocks | AllowTabbedDocks | GroupedDragging);
        setWindowTitle("Qlock");
        m_saved = project();
        m_workspace = new QStackedWidget;
        auto *editing = new QStackedWidget;
        m_workspace->addWidget(editing);
        editing->addWidget(m_show.timelineEditor(&m_undo));
        auto *composition = new QTabWidget;
        composition->addTab(m_show.graphView(&m_undo), tr("Graph"));
        composition->addTab(m_show.interactionEditor(), tr("Rules"));
        composition->addTab(m_show.activityView(), tr("Live"));
        composition->addTab(m_show.variablesView(), tr("Variables"));
        m_workspace->addWidget(composition);
        editing->addWidget(startPage(composition));
        const auto updateEditor = [this, editing] {
            editing->setCurrentIndex(m_show.currentTimeline() ? 0 : 1);
        };
        connect(&m_show, &scenario::Scenario::selectionChanged, editing, updateEditor);
        connect(&m_show, &scenario::Scenario::changed, editing, updateEditor);
        updateEditor();
        m_workspace->addWidget(m_show.sequenceEditor(&m_undo));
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
        const QStringList modes{tr("Timelines"), tr("Scenario"), tr("Cue list")};
        auto *group = new QActionGroup(this);
        for (int i = 0; i < modes.size(); ++i) {
            auto *action = bar->addAction(modes[i]);
            action->setCheckable(true);
            action->setShortcut(QKeySequence(int(Qt::CTRL) | (int(Qt::Key_1) + i)));
            group->addAction(action);
            m_modes.append(action);
            connect(action, &QAction::triggered, this, [this, i] { switchWorkspace(i); });
        }
        m_modes[0]->setChecked(true);
        bar->addSeparator();
        auto *simulation = bar->addAction(tr("Simulation"));
        simulation->setCheckable(true);
        simulation->setChecked(m_show.simulation());
        simulation->setToolTip(tr("Enable simulation to keep show output local."));
        connect(simulation, &QAction::toggled, &m_show, &scenario::Scenario::setSimulation);
        connect(&m_show, &scenario::Scenario::simulationChanged, simulation, &QAction::setChecked);
        connect(bar->addAction(tr("Stop all")), &QAction::triggered, this,
                [this] { m_show.stopAll(m_show.sequencer()); });
        auto *spacer = new QWidget(bar);
        spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        bar->addWidget(spacer);
        m_status = new QLabel(bar);
        m_status->setObjectName("status");
        bar->addWidget(m_status);
        connect(&m_show, &scenario::Scenario::simulationChanged, this, &Workspace::updateStatus);
        updateStatus();

        bar->addSeparator();
        m_devices = addPanel("devices", false, false);
        m_library = addPanel("library", false, false);
        m_trace = addPanel("trace", false, false);
        for (auto *dock : {m_devices, m_library, m_trace})
            bar->addAction(dock->toggleViewAction());
        for (const auto &kind : m_settings.value("extraPanels").toStringList())
            addPanel(kind, false, true);
        restoreGeometry(m_settings.value("geometry").toByteArray());
        const int initial = qBound(0, m_settings.value("workspace", 0).toInt(), 2);
        applyWorkspace(initial);
    }

    ~Workspace() override { m_context.history.setStack(nullptr); }
    void selectWorkspace(int index) { switchWorkspace(qBound(0, index, 2)); }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        m_settings.setValue("workspace", m_workspace->currentIndex());
        m_settings.setValue("geometry", saveGeometry());
        m_settings.setValue("extraPanels", m_extraPanels);
        for (auto *dock : findChildren<QDockWidget *>(Qt::FindDirectChildrenOnly)) {
            if (auto *manager = dock->findChild<dm::Manager *>())
                m_settings.setValue(dock->property("railPageKey").toString(), manager->rail().current());
        }
        saveWorkspace();
        m_settings.setValue("autosave", project().toJson(QJsonDocument::Compact));
        QMainWindow::closeEvent(event);
    }

private:
    QWidget *startPage(QTabWidget *composition)
    {
        auto *page = new QWidget;
        auto *center = new QVBoxLayout(page);
        auto *card = new QWidget;
        card->setMinimumWidth(410);
        card->setMaximumWidth(560);
        center->addWidget(card, 0, Qt::AlignCenter);
        auto *layout = new QVBoxLayout(card);
        auto *title = new QLabel(tr("Start a project"));
        title->setObjectName("startTitle");
        layout->addWidget(title);
        const auto action = [card, layout](const QString &name, const QString &hint) {
            auto *button = new QPushButton(name, card);
            button->setObjectName("startAction");
            layout->addWidget(button);
            auto *detail = new QLabel(hint, card);
            detail->setWordWrap(true);
            layout->addWidget(detail);
            layout->addSpacing(14);
            return button;
        };
        connect(action(tr("Connect a device"), tr("Choose OSC, OSCQuery, MIDI or DMX in the Device Manager.")),
                &QPushButton::clicked, this, [this] { m_devices->show(); m_devices->raise(); });
        connect(action(tr("Create a timeline"), tr("Animate a target, add events and set the loop count.")),
                &QPushButton::clicked, this, [this] {
            const auto name = QInputDialog::getText(this, tr("New timeline"), tr("Name")).trimmed();
            if (!name.isEmpty()) m_show.addTimeline(name);
        });
        connect(action(tr("Build a sensor rule"), tr("Choose an input and the action it triggers.")),
                &QPushButton::clicked, this, [this, composition] {
            switchWorkspace(1);
            composition->setCurrentIndex(1);
        });
        connect(action(tr("Explore the demo"), tr("Try a presence sensor and simultaneous timelines in simulation.")),
                &QPushButton::clicked, this, &Workspace::openDemo);
        connect(action(tr("Open Krumb example"), tr("Drive Krumb over OSCQuery with cues, presets and a mapped OSC input.")),
                &QPushButton::clicked, this, &Workspace::openKrumbDemo);
        return page;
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
        switchWorkspace(2);
    }

    void openDemo()
    {
        if (!canReplace() || !loadProject(m_empty, m_show)) return;
        demo(m_show);
        m_undo.clear();
        remember({});
        switchWorkspace(1);
    }

    QJsonDocument project() const
    {
        return QJsonDocument(QJsonObject{{"format", "qlock-3"}, {"devices", m_context.devices.toJson()},
                                         {"show", m_show.toJson()}});
    }

    void remember(const QString &path)
    {
        m_path = path;
        m_saved = project();
        if (!path.isEmpty()) m_menu->addRecentFile(path);
        setWindowTitle((path.isEmpty() ? tr("Untitled") : QFileInfo(path).completeBaseName()) + " — Qlock");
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
            QMessageBox::warning(this, tr("Open project"), tr("This Qlock project could not be opened."));
            return;
        }
        m_undo.clear();
        remember(path);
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
        connect(m_menu, &pxs::AppMenu::openRequested, this, [this] {
            openProject(QFileDialog::getOpenFileName(this, tr("Open Qlock project"), {}, tr("Qlock projects (*.qlock)")));
        });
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
        for (const auto &kind : {QString("devices"), QString("library"), QString("trace"), QString("timelines"), QString("variables"), QString("sequences")}) {
            connect(m_panels->addAction(tr("New %1 panel").arg(panelTitle(kind))), &QAction::triggered, this,
                    [this, kind] { addPanel(kind, true, true); });
        }
        m_panels->addSeparator();
        auto *full = m_panels->addAction(tr("Full screen"));
        full->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F));
        connect(full, &QAction::triggered, this, [this] { isFullScreen() ? showNormal() : showFullScreen(); });
        m_panels->addSeparator();
    }

    static QString panelTitle(const QString &kind)
    {
        if (kind == "devices") return tr("Device Manager");
        if (kind == "library") return tr("Library");
        if (kind == "timelines") return tr("Timelines");
        if (kind == "variables") return tr("Variables");
        if (kind == "sequences") return tr("Sequences");
        return tr("Rehearsal");
    }

    QDockWidget *addPanel(const QString &kind, bool floating, bool extra)
    {
        auto *dock = new QDockWidget(panelTitle(kind), this);
        dock->setObjectName(kind + QString::number(++m_panelCount));
        auto *rail = new dm::Manager(m_context, dock);
        rail->setCompact(true);
        if (kind == "devices") {
            rail->addPage(dm::pages::osc(m_context));
            rail->addPage(dm::pages::oscQuery(m_context));
            rail->addPage(dm::pages::midi(m_context));
            rail->addPage(dm::pages::dmx(m_context));
            rail->addPage(dm::pages::fixtures(m_context));
            rail->addPage(dm::pages::ports(m_context));
        } else if (kind == "library") {
            rail->addPage({tr("Presets"), {}, icons::fixture, m_show.presetEditor()});
            rail->addPage({tr("Activity"), {}, icons::timeline, m_show.activityView()});
            rail->addPage({tr("Interactions"), {}, icons::osc, m_show.interactionEditor()});
            rail->addPage({tr("Variables"), {}, icons::osc, m_show.variablesView()});
            rail->addPage({tr("Timelines"), {}, icons::timeline, m_show.timelineList(&m_undo)});
        } else if (kind == "timelines") {
            rail->addPage({tr("All timelines"), {}, icons::timeline, m_show.timelineList(&m_undo)});
            rail->addPage({tr("Timeline"), {}, icons::timeline, m_show.timelineEditor(&m_undo)});
        } else if (kind == "variables") {
            rail->addPage({tr("Variables"), {}, icons::osc, m_show.variablesView()});
        } else if (kind == "sequences") {
            rail->addPage({tr("Sequence"), {}, icons::timecode, m_show.sequenceEditor(&m_undo)});
        } else {
            rail->addPage({tr("Events"), {}, icons::log, m_show.eventView()});
            rail->addPage({tr("Trace"), {}, icons::timeline, m_show.traceView()});
        }
        const auto key = dock->objectName() + "/page";
        rail->showPage(qBound(0, m_settings.value(key, 0).toInt(), rail->pageCount() - 1));
        dock->setProperty("railPageKey", key);
        auto *scroll = new QScrollArea(dock);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setWidget(rail);
        scroll->setMinimumWidth(kind == "devices" ? 280 : 245);
        dock->setWidget(scroll);
        addDockWidget(kind == "devices" ? Qt::LeftDockWidgetArea
                    : kind == "trace" ? Qt::BottomDockWidgetArea : Qt::RightDockWidgetArea, dock);
        m_panels->addAction(dock->toggleViewAction());
        if (extra) m_extraPanels.append(kind);
        if (floating) {
            dock->setFloating(true);
            dock->resize(580, 320);
            dock->show();
        }
        return dock;
    }

    void saveWorkspace()
    {
        m_settings.setValue(QString("workspaceLayout/%1").arg(m_workspace->currentIndex()), saveState());
    }

    void applyWorkspace(int index)
    {
        m_workspace->setCurrentIndex(index);
        m_modes[index]->setChecked(true);
        if (restoreState(m_settings.value(QString("workspaceLayout/%1").arg(index)).toByteArray())) return;
        for (auto *dock : {m_devices, m_library, m_trace}) dock->setFloating(false);
        addDockWidget(Qt::LeftDockWidgetArea, m_devices);
        addDockWidget(Qt::RightDockWidgetArea, m_library);
        addDockWidget(Qt::BottomDockWidgetArea, m_trace);
        m_devices->hide();
        m_library->hide();
        m_trace->setVisible(index == 1);
        if (index == 1) resizeDocks({m_trace}, {165}, Qt::Vertical);
    }

    void switchWorkspace(int index)
    {
        if (m_workspace->currentIndex() == index) return;
        saveWorkspace();
        applyWorkspace(index);
    }

    void updateStatus()
    {
        m_status->setText(m_show.simulation() ? tr("SIMULATION") : tr("●  LIVE OUTPUTS"));
        m_status->setStyleSheet(pxs::resolve(m_show.simulation() ? "color:@warn;" : "color:@live;", pxs::current()));
    }

public:
    static bool loadProject(const QJsonObject &object, scenario::Scenario &show)
    {
        if (object["format"] != "qlock-3" || !object["devices"].isObject() || !object["show"].isObject()) return false;
        const auto deviceState = object["devices"].toObject();
        pxs::core::device::Registry validation;
        if (!validation.fromJson(QJsonDocument(deviceState).toJson(QJsonDocument::Compact).toStdString())) return false;
        return show.fromJson(object["show"].toObject(), [&] {
            show.setSimulation(true);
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
    QStackedWidget *m_workspace = nullptr;
    QMenu *m_panels = nullptr;
    QDockWidget *m_devices = nullptr, *m_library = nullptr, *m_trace = nullptr;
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
                      {.snapshot = show.presets().at(0).id, .description = "Noir"}};
    show.sequencer().add(sequence);
}

static void krumbDemo(scenario::Scenario &show, const QString &host, quint16 port)
{
    using namespace pxs::devices;
    auto &devices = show.context().devices;
    const auto krumb = devices.addOscQuery(host, port);
    const auto input = devices.addEndpoint({.name = "Krumb example control", .host = "127.0.0.1", .port = 9010});
    const auto controller = devices.add(Device{.name = "Krumb example controller",
        .addresses = {{"/qlock/energy"}, {"/qlock/accent"}}, .patches = {{input, Direction::In}}});
    show.saveVariable({.name = "Energy", .source = {controller, "/qlock/energy"}, .mapping = true,
                       .inputHigh = 127, .outputHigh = 12, .smoothing = 140});
    show.saveVariable({.name = "Accent", .source = {controller, "/qlock/accent"}, .mapping = true,
                       .inputHigh = 127});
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
        {.snapshot = show.presets().at(0).id, .description = "Prepare quiet texture"},
        {.description = "Loop position drift", .timeline = drift, .loop = tl::Loop::Loop},
        {.description = "Play octave accent", .timeline = accent, .loop = tl::Loop::Once},
        {.description = "Stop and mute", .actions = {
            {.description = "Stop position drift", .timeline = drift, .action = tl::Action::Stop},
            {.description = "Stop accent", .timeline = accent, .action = tl::Action::Stop},
            {.snapshot = show.presets().at(1).id, .description = "Mute Krumb"}}}
    };
    show.sequencer().setCurrent(show.sequencer().add(std::move(sequence)));
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationVersion(QLOCK_VERSION);
    app.setApplicationName("Qlock");
    app.setOrganizationName("PixelStereo");
    app.setWindowIcon(app::appIcon());
    const auto arguments = app.arguments();
    const bool test = arguments.contains("--smoke-test");
    const int preview = arguments.indexOf("--preview");
    if (test || preview >= 0) app.setOrganizationName("QlockPreview");
    auto palette = pxs::graphite();
    palette.link = QColor("#8ddcc8");
    palette.live = QColor("#74e1bc");
    palette.secondaryAccent = QColor("#b6a4ed");
    palette.warn = QColor("#e6bc74");
    pxs::apply(app, palette, R"(
        QToolBar { padding: 4px; spacing: 5px; border: 0; background: @alternate; }
        QLabel#wordmark { font-weight: 750; font-size: 19px; padding: 2px 14px 2px 8px; }
        QLabel#startTitle { font-size: 24px; font-weight: 700; padding-bottom: 14px; }
        QPushButton#startAction { text-align: left; padding: 10px 14px; font-weight: 650; border-left: 3px solid @link; }
        QLabel#status { font-size: 10px; font-weight: 700; padding: 0 12px; }
        QDockWidget::title { background: @alternate; padding: 4px 8px; }
        QHeaderView::section { padding: 4px 6px; }
        QPushButton#go { background: @warn; color: #24211a; font-weight: 750; padding: 5px 14px; }
        QPushButton#go:disabled { background: @button; color: @muted; }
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
        if (!show.simulation()) dmx.submit(devices.dmxUniverses());
    });
    const auto refreshDmx = [&] {
        if (show.simulation()) { dmx.stop(); return; }
        dmx.follow(devices.dmxOutputs());
        dmx.submit(devices.dmxUniverses());
    };
    QObject::connect(&devices, &pxs::devices::Devices::outputsChanged, &app, refreshDmx);
    QObject::connect(&show, &scenario::Scenario::simulationChanged, &app, refreshDmx);
    const QJsonObject empty{{"format", "qlock-3"}, {"devices", devices.toJson()}, {"show", show.toJson()}};
    const QSettings settings;
    if (test || (preview >= 0 && arguments.value(preview + 1) != "start"))
        demo(show);
    else if (preview < 0 && settings.value("restore", true).toBool())
        Workspace::loadProject(QJsonDocument::fromJson(settings.value("autosave").toByteArray()).object(), show);
    Workspace workspace(show, empty);
    if (!test && preview < 0 && settings.value("discover", true).toBool())
        QTimer::singleShot(250, &devices, &pxs::devices::Devices::startDiscovery);
    if (preview >= 0 && preview + 2 < arguments.size()) {
        const int page = arguments[preview + 1].toInt();
        workspace.selectWorkspace(page);
        workspace.show();
        if (page == 1) {
            show.sequencer().go();
            show.startRecording();
            const auto source = show.variables().first().source;
            QTimer::singleShot(350, &app, [&, source] { show.simulate(source, 19); });
            QTimer::singleShot(650, &app, [&, source] { show.simulate(source, 44); });
            QTimer::singleShot(1000, &app, [&, source] { show.simulate(source, 127); });
            QTimer::singleShot(1450, &app, [&] { show.stopRecording(); });
        }
        QTimer::singleShot(page == 1 ? 4100 : 450, &app, [&] {
            app.exit(workspace.grab().save(arguments[preview + 2]) ? 0 : 1);
        });
    } else if (test) {
        workspace.show();
#ifdef QLOCK_TESTS
        if (arguments.contains("--oscquery-load")) return runNamespaceTest(app, devices);
#endif
        workspace.selectWorkspace(1);
        const auto trigger = show.triggers().first();
        const auto background = show.currentTimeline();
        show.transport(background, tl::Action::Play);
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
            && show.triggers().isEmpty() && show.variables().isEmpty() && show.simulation();
        krumbDemo(show, "127.0.0.1", 1);
        const auto densityRule = show.triggers().first();
        const auto accentRule = show.triggers().last();
        const auto drift = show.currentTimeline();
        const auto example = show.toJson();
        const bool exampleRoundTrip = show.fromJson(example) && show.toJson() == example;
        auto &cues = show.sequencer();
        const bool sequenceStarted = cues.goWithoutTiming() && cues.goWithoutTiming()
            && show.animation(drift)->state == tl::State::Playing;
        auto invalidProject = empty;
        invalidProject["show"] = QJsonObject{};
        const bool rejectedWithoutStopping = !Workspace::loadProject(invalidProject, show)
            && show.animation(drift)->state == tl::State::Playing && show.toJson() == example;
        show.simulate(show.variables().first().source, 127);
        show.simulate(show.variables().last().source, 127);
        const bool exampleResponds = show.value(densityRule.target) == 12
            && show.animation(accentRule.timeline)->state == tl::State::Playing;
        const bool sequenceStopped = cues.goWithoutTiming() && cues.goWithoutTiming()
            && show.animation(drift)->state == tl::State::Stopped
            && show.animation(accentRule.timeline)->state == tl::State::Stopped
            && show.value({densityRule.target.device, "/output/gain"}) == 0;
        QTimer::singleShot(250, &app, [&app, ok = below && parallel && roundTrip && preset && deleted && blank
                && exampleRoundTrip && sequenceStarted && rejectedWithoutStopping && exampleResponds && sequenceStopped] {
            app.exit(ok ? 0 : 1);
        });
    } else {
        workspace.showMaximized();
    }
    return app.exec();
}

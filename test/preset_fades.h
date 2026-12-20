#pragma once

// Exercise both editors, project round-trip, the live display and the actual GO path.
template<class Workspace>
int testPresetFades(pxs::scenario::Scenario &show, Workspace &window, QJsonObject project, const QString &preview)
{
    using namespace pxs::scenario;
    const auto spin = [](int ms) {
        QEventLoop loop;
        QTimer::singleShot(ms, &loop, &QEventLoop::quit);
        loop.exec();
    };
    const Address level{42, "/level"}, color{42, "/color"};
    show.setPresets({{"Black", Preset::Scope::Custom, {{level, 0}, {color, 0}}},
                     {"Sunrise", Preset::Scope::Custom, {{level, 1}, {color, 1}}}});
    window.selectWorkspace(0);
    auto *bank = window.template findChild<QTableWidget *>("savedPresets");
    auto *edit = window.template findChild<QPushButton *>("editPreset");
    if (!bank || !edit) return 1;
    bank->selectRow(1);
    if (!edit->isEnabled()) return 16;
    bool saved = false;
    QTimer::singleShot(0, &window, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        auto *fade = dialog->findChild<QDoubleSpinBox *>("presetFade");
        auto *parameters = dialog->findChild<QTreeWidget *>("presetParameters");
        if (fade && parameters && parameters->topLevelItemCount() == 2) {
            fade->setValue(.5);
            auto *item = parameters->topLevelItem(1);
            auto *delay = qobject_cast<QLineEdit *>(parameters->itemWidget(item, 3));
            auto *time = qobject_cast<QLineEdit *>(parameters->itemWidget(item, 2));
            auto *curve = qobject_cast<QComboBox *>(parameters->itemWidget(item, 4));
            if (delay && time && curve) {
                delay->setText("1");
                delay->editingFinished();
                time->setText("0.25");
                time->editingFinished();
                curve->setCurrentIndex(3);
                saved = true;
            }
        }
        dialog->accept();
    });
    edit->click();
    if (!saved) return 2;
    show.appendPresetCue(0, nullptr);
    show.appendPresetCue(1, nullptr);
    show.appendPresetCue(0, nullptr);
    window.compose(4);
    auto *tabs = window.template findChild<QStackedWidget *>("composition");
    QWidget *page = tabs->currentWidget();
    auto *table = page->findChild<QTableWidget *>("sequenceSteps");
    auto *inspect = page->findChild<QPushButton *>("inspectStep");
    if (!table || !inspect) return 3;
    table->selectRow(1);
    if (!inspect->isEnabled()) return 4;
    saved = false;
    QTimer::singleShot(0, &window, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        auto *fade = dialog->findChild<QDoubleSpinBox *>("stepFade");
        auto *curve = dialog->findChild<QComboBox *>("stepCurve");
        auto *apply = dialog->findChild<QPushButton *>("applyStep");
        if (fade && curve && apply) {
            fade->setValue(2);
            curve->setCurrentIndex(2);
            if (!preview.isEmpty()) dialog->grab().save(preview + "-editor.png");
            apply->click();
            saved = true;
        }
        dialog->accept();
    });
    inspect->click();
    project["show"] = show.toJson();
    const auto bytes = QJsonDocument(project).toJson(QJsonDocument::Compact);
    if (!saved || !Workspace::loadProject(QJsonDocument::fromJson(bytes).object(), show)) return 5;
    auto &seq = show.sequencer();
    const auto step = seq.sequence(seq.current()).steps.at(1);
    if (step.fade.seconds != 2 || step.fade.curve != 1 || show.presetDuration(2, step.fade, {}) != 2) return 6;
    const auto *base = show.preset(2);
    const auto key = Preset::key(color);
    if (!base || base->fade != .5 || base->delayAt(key) != 1 || base->timeAt(key) != .25 || base->curveAt(key) != 2) return 7;
    window.selectWorkspace(2);
    if (!seq.go() || !seq.go() || !show.fadingPresets()) return 8;
    spin(410);
    const auto halfway = show.value(level);
    if (!halfway || *halfway <= 0 || *halfway >= .2 || show.value(color) != 0) return 9;
    if (!preview.isEmpty()) window.grab().save(preview + "-live.png");
    bool visible = false;
    for (auto *grid : window.template findChildren<QTableWidget *>("presetTransitions"))
        if (grid->isVisible() && grid->rowCount() == 1) visible = true;
    if (!visible) return 10;
    spin(1750);
    if (show.fadingPresets() || show.value(level) != 1 || show.value(color) != 1) return 11;
    if (!seq.go() || show.value(level) != 0) return 12;
    if (!show.recall(1) || !show.recall(0) || show.fadingPresets()) return 13;
    if (!show.recall(1)) return 14;
    show.stopAll(seq);
    if (show.fadingPresets()) return 15;
    auto sequence = seq.sequence(seq.current());
    sequence.steps[1].next = pxs::Sequencer::Continue::AutoFollow;
    sequence.steps[1].fade.seconds = .15;
    auto &local = sequence.steps[1].presetOverrides;
    local.times[key] = .15;
    local.delays[key] = .4;
    local.curves[key] = 4;
    seq.setSequence(seq.current(), sequence);
    if (!show.fromJson(show.toJson())) return 17;
    const auto &restored = seq.sequence(seq.current()).steps.at(1);
    if (restored.presetOverrides.curveAt(key) != 4 ||
        std::abs(show.presetDuration(2, restored.fade, restored.presetOverrides) - .55) > 1e-6) return 18;
    if (!seq.go() || !seq.go()) return 19;
    spin(260);
    if (seq.position() != 1 || show.value(level) != 1 || show.value(color) != 0) return 20;
    spin(500);
    if (seq.position() != 2 || show.value(level) != 0 || show.fadingPresets()) return 21;
    return 0;
}

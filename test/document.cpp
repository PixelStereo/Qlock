#include <pxs/LoopPump.h>
#include <pxs/Scenario.h>
#include <pxs/StepClipboard.h>

#include <QApplication>
#include <QUndoStack>
#include <iostream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    using namespace pxs;
    using namespace pxs::sequenceview;
    core::net::Loop network;
    LoopPump pump(network);
    devices::Devices devices(network, "Document test");
    devicemanager::Context context(devices, "Document test");
    QUndoStack history;
    {
        scenario::Scenario show(context);
        auto &seq = show.sequencer();
        core::sequence::Document document;
        auto &list = document.sequences.emplace_back();
        list.id = 42;
        list.name = "Original";
        list.steps.emplace_back().snapshot = 7;
        seq.setDocument(document);
        const auto token = seq.documentToken();
        if (!copySteps(list.steps, token)) return 1;
        const auto copied = readSteps(token);
        if (copied.size() != 1 || copied.front().snapshot != 7) return 2;

        auto edited = seq.sequence(0);
        edited.name = "Edited";
        history.push(new SetSequence(seq, 0, seq.sequence(0), edited, "Rename"));
        if (seq.sequence(0).name != "Edited" || seq.documentToken() != token) return 3;
        history.undo();
        if (seq.sequence(0).name != "Original") return 4;
        history.redo();

        list.name = "Replacement";
        seq.setDocument(document);
        bool foreign = false;
        if (!readSteps(seq.documentToken(), &foreign).empty() || !foreign) {
            std::cerr << "A cue crossed documents despite colliding IDs\n";
            return 5;
        }
        history.undo();
        if (seq.sequence(0).name != "Replacement") return 6;
        history.push(new SetSequence(seq, 0, seq.sequence(0), edited, "Rename again"));
    }
    // A window can outlive the model that created its undo history.
    history.undo();
    history.redo();
    return 0;
}

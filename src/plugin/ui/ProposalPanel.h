// PRISM Q — Panel de propuestas A/B/C (Fase 3): tres tarjetas, escucha a igual sonoridad, ciego y aplicar.
#pragma once

#include "../AnalysisController.h"
#include "../ProposalController.h"
#include "Theme.h"

namespace prism
{
class ProposalPanel final : public juce::Component
{
public:
    ProposalPanel (ProposalController& proposals, AnalysisController& analysis);

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    void paintCard (juce::Graphics&, juce::Rectangle<int> r, int displaySlot, const analysis::CandidateSet& set);
    void paintEmpty (juce::Graphics&, juce::Rectangle<int> r);
    juce::String cardTitle (int displaySlot, const analysis::CandidateSet& set) const;

    ProposalController& proposals;
    AnalysisController& analysis;
    juce::TextButton originalButton { "ORIGINAL" }, blindButton { "A CIEGAS" }, applyButton { "APLICAR" },
        yoursButton { juce::String::fromUTF8 ("TU VERSIÓN") }, restoreButton { "RESTAURAR" };
    juce::Label status;
    std::array<juce::Rectangle<int>, 3> cards;
    juce::Rectangle<int> footer;
    int hoveredCard = -1;
};
} // namespace prism

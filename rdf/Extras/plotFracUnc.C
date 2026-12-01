#include <TCanvas.h>
#include <TColor.h>
#include <TFile.h>
#include <TH1.h>
#include <TLegend.h>
#include <TString.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

void plotFracUnc(const char* filename,
                 const char* process = "sm_lin_quad_cM0")
{
    TFile file(filename, "READ");
    if (file.IsZombie()) return;

    const TString base = Form("histo_%s", process);
    auto* nominal = file.Get<TH1>(base.Data());
    if (!nominal) {
        std::cerr << "Missing nominal histogram: " << base << '\n';
        return;
    }

    struct Uncertainty {
        const char* suffix;
        const char* label;
        int color;
    };

    // Add one row here for each uncertainty you want to plot.
    const Uncertainty uncertainties[] = {
        {"CMS_eff_m_reco_2022", "Muon reco",     kBlue + 1},
        {"CMS_eff_e_reco_2022", "Electron reco", kRed + 1},
        // {"CMS_eff_m_id_2022", "Muon ID",       kGreen + 2},
        // {"pileup_13p6TeV",    "Pileup",        kMagenta + 1},
    };

    std::vector<std::unique_ptr<TH1>> curves;
    std::vector<const char*> labels;
    double ymax = 0.0;

    for (const auto& unc : uncertainties) {
        const TString name = base + "_" + unc.suffix;
        auto* up   = file.Get<TH1>((name + "Up").Data());
        auto* down = file.Get<TH1>((name + "Down").Data());

        if (!up || !down) {
            std::cerr << "Missing Up or Down for " << name << '\n';
            continue;
        }

        // Clone the nominal histogram to keep the same binning.
        auto h = std::unique_ptr<TH1>(
            static_cast<TH1*>(nominal->Clone(Form("frac_%s", unc.suffix))));
        h->SetDirectory(nullptr);
        h->Reset();

        for (int bin = 1; bin <= nominal->GetNbinsX(); ++bin) {
            const double y = nominal->GetBinContent(bin);
            if (y <= 0) continue;

            const double upShift   = std::abs(up->GetBinContent(bin) - y);
            const double downShift = std::abs(down->GetBinContent(bin) - y);
            const double fraction  = std::max(upShift, downShift) / y;

            h->SetBinContent(bin, fraction);
        }

        h->SetStats(false);
        h->SetFillStyle(0);
        h->SetLineColor(unc.color);
        h->SetLineWidth(2);

        ymax = std::max(ymax, h->GetMaximum());
        labels.push_back(unc.label);
        curves.push_back(std::move(h));
    }

    if (curves.empty()) return;

    TCanvas canvas("c", "", 1000, 650);
    canvas.SetTicks();
    canvas.SetRightMargin(0.28);

    TLegend legend(0.74, 0.60, 0.99, 0.89);
    legend.SetBorderSize(0);
    legend.SetFillStyle(0);
    legend.SetTextSize(0.025);

    curves[0]->SetTitle("Bins");
    curves[0]->SetMinimum(0.0);
    curves[0]->SetMaximum(std::max(0.01, 1.15 * ymax));

    for (std::size_t i = 0; i < curves.size(); ++i) {
        curves[i]->Draw(i == 0 ? "HIST" : "HIST SAME");
        legend.AddEntry(curves[i].get(), labels[i], "l");
    }

    legend.Draw();
    canvas.SaveAs(Form("fractional_uncertainty_%s.pdf", process));
}
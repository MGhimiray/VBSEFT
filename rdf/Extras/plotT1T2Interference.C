#include <TCanvas.h>
#include <TColor.h>
#include <TFile.h>
#include <TH1.h>
#include <TLegend.h>
#include <TLine.h>
#include <TString.h>
#include <TStyle.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>

//root -l -b -q 'plotT1T2Interference.C(1.0,20.0)'

void plotT1T2Interference(double c = 1.0, double cRef = 20.0)
{
    if (!std::isfinite(c) || !std::isfinite(cRef) || cRef == 0.0) {
        throw std::runtime_error(
            "c and cRef must be finite, and cRef must be nonzero.");
    }

    gStyle->SetOptStat(0);
    const double x = c / cRef;

    const TString directory =
        "/mnt/home/mghimiray/VBSStudies/Outputs_EFT/fakerrate/"
        "50GeV/1027/0000/datacards/merged";

    const auto sameBinning = [](const TH1 &a, const TH1 &b) {
        if (a.GetDimension() != 1 || b.GetDimension() != 1 ||
            a.GetNbinsX() != b.GetNbinsX()) {
            return false;
        }

        for (int bin = 1; bin <= a.GetNbinsX() + 1; ++bin) {
            if (a.GetXaxis()->GetBinLowEdge(bin) !=
                b.GetXaxis()->GetBinLowEdge(bin)) {
                return false;
            }
        }
        return true;
    };

    std::unique_ptr<TH1> smOnly;

    const auto loadLinear = [&](const char *op, bool saveSM) {
        const TString path = directory + Form(
            "/output_sswwAnalysis1027_%s_2022to2025_bin0.root", op);

        TFile file(path.Data(), "READ");
        if (file.IsZombie()) {
            throw std::runtime_error(Form("Cannot open %s", path.Data()));
        }

        const auto *sm = file.Get<TH1>("histo_sm");
        const auto *full = file.Get<TH1>(Form("histo_sm_lin_quad_c%s", op));
        const auto *quad = file.Get<TH1>(Form("histo_quad_c%s", op));

        if (!sm || !full || !quad ||
            !sameBinning(*sm, *full) || !sameBinning(*sm, *quad)) {
            throw std::runtime_error(
                Form("Missing or incompatible templates for %s", op));
        }

        if (saveSM) {
            smOnly.reset(static_cast<TH1 *>(sm->Clone("sm_only")));
            smOnly->SetDirectory(nullptr);
        }

        std::unique_ptr<TH1> linear(
            static_cast<TH1 *>(sm->Clone(Form("sm_lin_%s", op))));
        linear->SetDirectory(nullptr);
        linear->Reset();

        int negativeBins = 0;
        for (int bin = 1; bin <= sm->GetNbinsX(); ++bin) {
            const double smYield = sm->GetBinContent(bin);
            const double interference = full->GetBinContent(bin)
                                      - smYield - quad->GetBinContent(bin);
            const double yield = smYield + x * interference;
            linear->SetBinContent(bin, yield);

            if (yield < 0.0) {
                ++negativeBins;
                std::cout << op << " bin " << bin << ": "
                          << yield << " events\n";
            }
        }

        std::cout << op << " integral: " << linear->Integral() << " events"
                  << " (" << negativeBins << " negative bins)\n";
        return linear;
    };

    std::cout << "c = " << c << " TeV^-4, cRef = " << cRef
              << " TeV^-4, x = " << x << '\n';

    auto t1 = loadLinear("T1", true);
    auto t2 = loadLinear("T2", false);

    if (!sameBinning(*t1, *t2)) {
        throw std::runtime_error("T1 and T2 have different binning.");
    }

    std::cout << "SM-only integral: " << smOnly->Integral() << " events\n";

    smOnly->SetLineColor(kBlack);
    smOnly->SetLineWidth(3);
    smOnly->SetLineStyle(1);

    t1->SetLineColor(kRed + 1);
    t1->SetLineWidth(3);
    t1->SetLineStyle(1);

    t2->SetLineColor(kBlue + 1);
    t2->SetLineWidth(3);
    t2->SetLineStyle(2);

    smOnly->SetTitle(Form(
        "EFT curves at c = %g TeV^{-4};Template bin;Signal yield [events]", c));

    const double ymin = std::min({
        0.0, smOnly->GetMinimum(), t1->GetMinimum(), t2->GetMinimum()
    });
    const double ymax = std::max({
        0.0, smOnly->GetMaximum(), t1->GetMaximum(), t2->GetMaximum()
    });
    const double span = std::max(1.0, ymax - ymin);
    smOnly->SetMinimum(ymin - 0.10 * span);
    smOnly->SetMaximum(ymax + 0.20 * span);

    TCanvas canvas("canvasT1T2", "SM and linear EFT templates", 900, 650);
    canvas.SetTicks();

    smOnly->Draw("HIST");

    TLine zero(smOnly->GetXaxis()->GetXmin(), 0.0,
               smOnly->GetXaxis()->GetXmax(), 0.0);
    zero.SetLineColor(kGray + 2);
    zero.SetLineStyle(3);
    zero.Draw();

    t1->Draw("HIST SAME");
    t2->Draw("HIST SAME");

    TLegend legend(0.52, 0.72, 0.88, 0.89);
    legend.SetBorderSize(0);
    legend.SetFillStyle(0);
    legend.AddEntry(smOnly.get(), "SM only (c = 0)", "l");
    legend.AddEntry(t1.get(), "T1: SM + interference", "l");
    legend.AddEntry(t2.get(), "T2: SM + interference", "l");
    legend.Draw();

    const TString output = Form("sm_and_interference_T1_T2_1027_c%g_ref%g",
                                c, cRef);
    canvas.SaveAs((output + ".pdf").Data());
    canvas.SaveAs((output + ".png").Data());
}
#include <TCanvas.h>
#include <TFile.h>
#include <TH1.h>
#include <TLegend.h>
#include <TString.h>
#include <TStyle.h>

#include <algorithm>
#include <iostream>
#include <memory>

void plotEFTTemplates(TString inputFileName,
                      TString op = "cM0",
                      bool normalize = false,
                      bool logy = false)
{
    gStyle->SetOptStat(0);

    std::unique_ptr<TFile> file(TFile::Open(inputFileName.Data(), "READ"));
    if (!file || file->IsZombie()) {
        std::cerr << "ERROR: cannot open " << inputFileName << '\n';
        return;
    }

    const TString slqName = Form("histo_sm_lin_quad_%s", op.Data());
    const TString quadName = Form("histo_quad_%s", op.Data());

    const auto *smInput = file->Get<TH1>("histo_sm");
    const auto *slqInput = file->Get<TH1>(slqName.Data());
    const auto *quadInput = file->Get<TH1>(quadName.Data());

    if (!smInput || !slqInput || !quadInput) {
        std::cerr << "ERROR: expected TH1 templates histo_sm, "
                  << slqName << ", and " << quadName << '\n';
        return;
    }

    const auto sameBinning = [](const TH1 &first, const TH1 &second) {
        if (first.GetDimension() != 1 || second.GetDimension() != 1 ||
            first.GetNbinsX() != second.GetNbinsX()) {
            return false;
        }

        for (int bin = 1; bin <= first.GetNbinsX() + 1; ++bin) {
            if (first.GetXaxis()->GetBinLowEdge(bin) !=
                second.GetXaxis()->GetBinLowEdge(bin)) {
                return false;
            }
        }
        return true;
    };

    if (!sameBinning(*smInput, *slqInput) ||
        !sameBinning(*smInput, *quadInput)) {
        std::cerr << "ERROR: the templates have different binning "
                  << "or are not one-dimensional.\n";
        return;
    }

    const auto clone = [](const TH1 &source, const TString &name) {
        std::unique_ptr<TH1> histogram(
            static_cast<TH1 *>(source.Clone(name.Data())));
        histogram->SetDirectory(nullptr);
        return histogram;
    };

    auto h_sm = clone(*smInput, Form("sm_%s", op.Data()));
    auto h_sl = clone(*slqInput, Form("sm_lin_%s", op.Data()));
    auto h_slq = clone(*slqInput, Form("sm_lin_quad_%s", op.Data()));

    if (!h_sl->Add(quadInput, -1.0)) {
        std::cerr << "ERROR: could not subtract the quadratic template.\n";
        return;
    }

    file.reset();

    const double smYield = h_sm->Integral();
    const double slYield = h_sl->Integral();
    const double slqYield = h_slq->Integral();

    std::cout << "\n===== EFT TEMPLATE CHECK =====\n"
              << "File                = " << inputFileName << '\n'
              << "Operator            = " << op << '\n'
              << "SM                  = " << smYield << '\n'
              << "SM + Linear         = " << slYield << '\n'
              << "SM + Linear + Quad  = " << slqYield << '\n'
              << "Linear              = " << slYield - smYield << '\n'
              << "Quadratic           = " << slqYield - slYield << '\n';

    int negativeBins = 0;
    for (int bin = 1; bin <= h_sl->GetNbinsX(); ++bin) {
        const double yield = h_sl->GetBinContent(bin);
        if (yield < 0.0) {
            ++negativeBins;
            std::cout << "Negative SM + Linear bin " << bin
                      << ": SM = " << h_sm->GetBinContent(bin)
                      << ", SM + Linear = " << yield
                      << ", SM + Linear + Quad = "
                      << h_slq->GetBinContent(bin) << '\n';
        }
    }
    std::cout << "Negative SM + Linear bins = " << negativeBins << '\n';

    if (normalize) {
        if (smYield <= 0.0 || slYield <= 0.0 || slqYield <= 0.0) {
            std::cerr << "ERROR: unit-area normalization requires "
                      << "a positive integral for each template.\n";
            return;
        }

        h_sm->Scale(1.0 / smYield);
        h_sl->Scale(1.0 / slYield);
        h_slq->Scale(1.0 / slqYield);
    }

    h_sm->SetLineColor(kBlack);
    h_sm->SetLineWidth(3);

    h_sl->SetLineColor(kBlue + 1);
    h_sl->SetLineWidth(3);
    h_sl->SetLineStyle(2);

    h_slq->SetLineColor(kRed + 1);
    h_slq->SetLineWidth(3);

    h_sm->SetTitle("");
    h_sm->GetXaxis()->SetTitle("Bin");
    h_sm->GetYaxis()->SetTitle(normalize ? "Normalized yield" : "Events");

    const double ymin = std::min({
        h_sm->GetMinimum(), h_sl->GetMinimum(), h_slq->GetMinimum()
    });
    const double ymax = std::max({
        h_sm->GetMaximum(), h_sl->GetMaximum(), h_slq->GetMaximum()
    });

    if (logy && (ymin < 0.0 || ymax <= 0.0)) {
        std::cout << "Using a linear y axis to show nonpositive yields.\n";
        logy = false;
    }

    if (logy) {
        double smallestPositive = ymax;
        for (const TH1 *histogram : {h_sm.get(), h_sl.get(), h_slq.get()}) {
            for (int bin = 1; bin <= histogram->GetNbinsX(); ++bin) {
                const double yield = histogram->GetBinContent(bin);
                if (yield > 0.0) {
                    smallestPositive = std::min(smallestPositive, yield);
                }
            }
        }
        h_sm->SetMinimum(0.5 * smallestPositive);
        h_sm->SetMaximum(10.0 * ymax);
    } else {
        const double lower = std::min(0.0, ymin);
        const double upper = std::max(0.0, ymax);
        const double span = upper - lower;
        h_sm->SetMinimum(lower < 0.0 ? lower - 0.10 * span : 0.0);
        h_sm->SetMaximum(span > 0.0 ? upper + 0.25 * span : 1.0);
    }

    const TString tag = normalize ? "normalized" : "raw";
    const TString outbase = Form("eft_templates_%s_%s%s",
                                 op.Data(), tag.Data(), logy ? "_log" : "");

    auto *canvas = new TCanvas(Form("canvas_%s", outbase.Data()),
                               "EFT template comparison", 900, 800);
    canvas->SetTicks();
    canvas->SetLogy(logy);

    auto *smDrawn = h_sm->DrawCopy("HIST");
    auto *slDrawn = h_sl->DrawCopy("HIST SAME");
    auto *slqDrawn = h_slq->DrawCopy("HIST SAME");

    auto *legend = new TLegend(0.52, 0.71, 0.88, 0.88);
    legend->SetBorderSize(0);
    legend->SetFillStyle(0);
    legend->AddEntry(smDrawn, "SM", "l");
    legend->AddEntry(slDrawn, "SM + Linear", "l");
    legend->AddEntry(slqDrawn, "SM + Linear + Quadratic", "l");
    legend->SetBit(TObject::kCanDelete);
    legend->Draw();

    canvas->SaveAs(outbase + ".pdf");
    canvas->SaveAs(outbase + ".png");

    std::cout << "Saved " << outbase << ".pdf and " << outbase << ".png\n";
}
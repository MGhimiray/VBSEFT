#include <TCanvas.h>
#include <TColor.h>
#include <TFile.h>
#include <TGraph.h>
#include <TH1.h>
#include <TLegend.h>
#include <TLine.h>
#include <TMultiGraph.h>
#include <TString.h>

#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

void checksignal(double cMin = -20.0,
                 double cMax = 20.0,
                 int points = 401,
                 double cRef = 20.0,
                 bool plotRatio = false)
{
    if (!std::isfinite(cMin) || !std::isfinite(cMax) ||
        cMax <= cMin || points < 2) {
        throw std::runtime_error("Choose cMin < cMax and at least two points.");
    }
    if (!std::isfinite(cRef) || cRef == 0.0) {
        throw std::runtime_error("cRef must be finite and nonzero.");
    }

    const TString shapesDir =
        "/mnt/home/mghimiray/VBSStudies/Outputs_EFT/fakerrate/"
        "50GeV/1024/0000/datacards/merged";

    struct Bin {
        double sm;
        double interference;
        double quadratic;
    };

    struct OperatorStyle {
        const char *name;
        int color;
    };

    const OperatorStyle operators[] = {
        {"T0", kBlack},
        {"T1", kRed + 1},
        {"T2", kBlue + 1},
        {"S0", kOrange + 1},
        {"M0", kGreen + 2},
        {"M1", kMagenta + 1},
        {"M7", kCyan + 2}
    };

    struct Sample {
        TString op;
        int color;
        double smYield;
        std::vector<Bin> bins;
    };

    std::vector<Sample> samples;

    for (const auto &entry : operators) {
        const TString op = entry.name;
        const TString path = shapesDir + Form(
            "/output_sswwAnalysis1024_%s_2022to2025_bin0.root", op.Data());

        TFile file(path.Data(), "READ");
        if (file.IsZombie()) {
            throw std::runtime_error(Form("Cannot open %s", path.Data()));
        }

        const auto *sm = file.Get<TH1>("histo_sm");
        const auto *full = file.Get<TH1>(
            Form("histo_sm_lin_quad_c%s", op.Data()));
        const auto *quad = file.Get<TH1>(Form("histo_quad_c%s", op.Data()));

        if (!sm || !full || !quad) {
            throw std::runtime_error(Form("Missing templates for %s", op.Data()));
        }

        const int nbins = sm->GetNbinsX();
        for (const TH1 *hist : {sm, full, quad}) {
            if (hist->GetDimension() != 1 || hist->GetNbinsX() != nbins) {
                throw std::runtime_error(
                    Form("Incompatible histograms for %s", op.Data()));
            }
            for (int i = 1; i <= nbins + 1; ++i) {
                if (hist->GetXaxis()->GetBinLowEdge(i) !=
                    sm->GetXaxis()->GetBinLowEdge(i)) {
                    throw std::runtime_error(
                        Form("Different bin edges for %s", op.Data()));
                }
            }
        }

        const double smYield = sm->Integral(1, nbins);
        if (!std::isfinite(smYield) || smYield <= 0.0) {
            throw std::runtime_error(
                Form("Invalid SM integral for %s", op.Data()));
        }

        Sample sample{op, entry.color, smYield, {}};
        for (int i = 1; i <= nbins; ++i) {
            const double s = sm->GetBinContent(i);
            const double q = quad->GetBinContent(i);
            const double interference = full->GetBinContent(i) - s - q;
            sample.bins.push_back({s, interference, q});
        }
        samples.push_back(sample);
    }

    const TString base = plotRatio
        ? "eft_signal_vs_c_1024_ratio"
        : "eft_signal_vs_c_1024_events";

    std::ofstream csv((base + ".csv").Data());
    if (!csv) {
        throw std::runtime_error("Cannot open output CSV.");
    }

    csv << "operator,c_TeV_m4,c_ref_TeV_m4,x_c_over_c_ref,sm_yield,"
           "linear_yield,linear_over_sm,full_yield,"
           "negative_linear_bin_count,negative_linear_bin_indices\n";
    csv << std::setprecision(10);

    TCanvas canvas("signalVsC", "Linear-only EFT signal", 900, 650);
    canvas.SetTicks();

    TMultiGraph curves;
    curves.SetTitle(plotRatio
        ? ";c [TeV^{-4}];Linear-only signal yield / SM signal yield"
        : ";c [TeV^{-4}];Linear-only signal yield [events]");

    TLegend legend(0.72, 0.65, 0.88, 0.88);
    legend.SetBorderSize(0);
    legend.SetFillStyle(0);

    const double step = (cMax - cMin) / (points - 1);
    for (const auto &sample : samples) {
        auto *graph = new TGraph(points);
        graph->SetLineColor(sample.color);
        graph->SetLineWidth(3);

        for (int p = 0; p < points; ++p) {
            const double c = cMin + p * step;
            const double x = c / cRef;

            double linearYield = 0.0;
            double fullYield = 0.0;
            int negativeCount = 0;
            std::ostringstream negativeBins;

            for (std::size_t i = 0; i < sample.bins.size(); ++i) {
                const auto &bin = sample.bins[i];
                const double linearBin = bin.sm + x * bin.interference;
                const double fullBin = linearBin + x * x * bin.quadratic;

                linearYield += linearBin;
                fullYield += fullBin;

                if (linearBin < 0.0) {
                    if (negativeCount > 0) negativeBins << ' ';
                    negativeBins << i + 1;
                    ++negativeCount;
                }
            }

            const double strength = linearYield / sample.smYield;
            graph->SetPoint(p, c, plotRatio ? strength : linearYield);

            csv << sample.op.Data() << ',' << c << ',' << cRef << ','
                << x << ',' << sample.smYield << ',' << linearYield << ','
                << strength << ',' << fullYield << ',' << negativeCount
                << ',' << negativeBins.str() << '\n';
        }

        curves.Add(graph, "L");
        legend.AddEntry(graph, sample.op.Data(), "l");
    }

    curves.Draw("A");

    // The 1024 samples use the same SM template. Draw its yield as a guide.
    const double smReference = plotRatio ? 1.0 : samples.front().smYield;
    TLine smLine(cMin, smReference, cMax, smReference);
    smLine.SetLineColor(kGray + 2);
    smLine.SetLineStyle(2);
    smLine.Draw();
    legend.Draw();

    canvas.SaveAs((base + ".pdf").Data());
    canvas.SaveAs((base + ".png").Data());

    std::cout << "Template reference coefficient: " << cRef << " TeV^-4\n"
              << "Saved " << base << ".pdf, .png, and .csv\n";
}
#include <TCanvas.h>
#include <TColor.h>
#include <TFile.h>
#include <TH1.h>
#include <TLegend.h>
#include <TString.h>
#include <TStyle.h>
#include <TSystem.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// root -l -b -q 'plotAllEFTTemplates.C(1.0, 1.0, true, 1027, "M0,M1,M7,S0,T0,T1,T2")'

void plotAllEFTTemplates(double c = 1.0,
                         double cRef = 1.0,
                         bool runHadd = false,
                         int variable = 1024,
                         const char* operatorList = "M0,M1,M7,S0,T0,T1,T2",
                         bool logY = false,
                         bool showLinear = true)
{
    if (!std::isfinite(c) || !std::isfinite(cRef) || cRef == 0.0) {
        throw std::runtime_error("c and cRef must be finite, with cRef nonzero.");
    }

    std::string names = operatorList;
    std::replace(names.begin(), names.end(), ',', ' ');
    std::istringstream input(names);
    std::vector<std::string> operators;
    for (std::string op; input >> op;) {
        if (op.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")
            != std::string::npos) {
            throw std::runtime_error("Invalid operator name: " + op);
        }
        if (std::find(operators.begin(), operators.end(), op) == operators.end()) {
            operators.push_back(op);
        }
    }
    if (operators.empty()) {
        throw std::runtime_error("Specify at least one operator.");
    }

    const TString directory = Form(
        "/mnt/home/mghimiray/VBSStudies/Outputs_EFT/fakerrate/"
        "50GeV/%d/0000/datacards", variable);
    const TString mergedDir = directory + "/merged";
    const int eras[] = {20220, 20221, 20230, 20231, 20240, 20250};

    if (runHadd && gSystem->AccessPathName(mergedDir.Data()) &&
        gSystem->mkdir(mergedDir.Data(), true) != 0) {
        throw std::runtime_error(Form("Cannot create %s", mergedDir.Data()));
    }

    const double x = c / cRef;
    gStyle->SetOptStat(0);
    std::cout << "c = " << c << ", cRef = " << cRef
              << " TeV^-4, x = " << x << '\n';

    const auto sameBinning = [](const TH1& a, const TH1& b) {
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

    const auto clone = [](const TH1& source, const char* name) {
        auto hist = std::unique_ptr<TH1>(static_cast<TH1*>(source.Clone(name)));
        hist->SetDirectory(nullptr);
        hist->SetFillStyle(0);
        return hist;
    };

    struct Curves {
        std::string op;
        std::unique_ptr<TH1> linear;
        std::unique_ptr<TH1> full;
    };

    const int colors[] = {
        kOrange + 7, kGreen + 2, kMagenta + 1, kCyan + 2,
        kViolet + 1, kRed + 1, kBlue + 1
    };

    std::unique_ptr<TH1> smOnly;
    std::vector<Curves> curves;

    for (const auto& op : operators) {
        const TString stem = Form("output_sswwAnalysis%d_%s", variable, op.c_str());
        const TString path = mergedDir + "/" + stem + "_2022to2025_bin0.root";

        if (runHadd) {
            // Stage the output so a failed merge leaves the previous file usable.
            const TString temporary = path + Form(".%d.tmp.root", gSystem->GetPid());
            TString command = Form("hadd -f '%s'", temporary.Data());

            for (int era : eras) {
                const TString source = directory + "/" + stem
                                     + Form("_%d_bin0.root", era);
                if (gSystem->AccessPathName(source.Data(), kReadPermission)) {
                    throw std::runtime_error(Form("Missing input: %s", source.Data()));
                }
                command += Form(" '%s'", source.Data());
            }

            std::cout << "Merging " << op << " across six eras\n";
            if (gSystem->Exec(command.Data()) != 0 ||
                gSystem->Rename(temporary.Data(), path.Data()) != 0) {
                gSystem->Unlink(temporary.Data());
                throw std::runtime_error(Form("Merge failed for %s", op.c_str()));
            }
        }

        TFile file(path.Data(), "READ");
        if (file.IsZombie()) {
            throw std::runtime_error(Form("Cannot open %s", path.Data()));
        }

        const auto* sm = file.Get<TH1>("histo_sm");
        const auto* fullRef = file.Get<TH1>(Form("histo_sm_lin_quad_c%s", op.c_str()));
        const auto* quad = file.Get<TH1>(Form("histo_quad_c%s", op.c_str()));
        if (!sm || !fullRef || !quad ||
            !sameBinning(*sm, *fullRef) || !sameBinning(*sm, *quad)) {
            throw std::runtime_error(
                Form("Missing or incompatible templates in %s", path.Data()));
        }

        if (!smOnly) {
            smOnly = clone(*sm, "sm_only");
        } else if (!sameBinning(*smOnly, *sm)) {
            throw std::runtime_error(Form("Different SM binning for %s", op.c_str()));
        }

        Curves result{
            op,
            clone(*sm, Form("sm_lin_%s", op.c_str())),
            clone(*sm, Form("sm_lin_quad_%s", op.c_str()))
        };
        result.linear->Reset();
        result.full->Reset();

        int negativeLinear = 0;
        int negativeFull = 0;
        for (int bin = 1; bin <= sm->GetNbinsX(); ++bin) {
            const double s = sm->GetBinContent(bin);
            const double q = quad->GetBinContent(bin);
            const double interference = fullRef->GetBinContent(bin) - s - q;
            const double linearYield = s + x * interference;
            const double fullYield = linearYield + x * x * q;

            if (!std::isfinite(linearYield) || !std::isfinite(fullYield)) {
                throw std::runtime_error(
                    Form("Nonfinite yield for %s in bin %d", op.c_str(), bin));
            }
            result.linear->SetBinContent(bin, linearYield);
            result.full->SetBinContent(bin, fullYield);
            negativeFull += fullYield < 0.0;

            if (linearYield < 0.0) {
                   ++negativeLinear;
            }
            
            std::cout << op
                      << " | bin " << bin
                      << " | SM = " << s
                      << " | SM + Lin + Quad = " << fullYield
                      << " | SM + Lin = " << linearYield
                      << '\n';
        }

        const int color = colors[curves.size() % (sizeof(colors) / sizeof(colors[0]))];
        result.linear->SetLineColor(color);
        result.linear->SetLineStyle(2);
        result.linear->SetLineWidth(2);
        result.full->SetLineColor(color);
        result.full->SetLineStyle(1);
        result.full->SetLineWidth(2);

        std::cout << op
                  << " | SM + Int: " << result.linear->Integral()
                  << " (" << negativeLinear << " negative bins)"
                  << " | SM + Int + Quad: " << result.full->Integral()
                  << " (" << negativeFull << " negative bins)\n";

        curves.push_back(std::move(result));
    }

    double ymin = 0.0;
    double ymax = 0.0;
    double minPositive = std::numeric_limits<double>::infinity();

    const auto updateRange = [&](const TH1& hist) {
        for (int bin = 1; bin <= hist.GetNbinsX(); ++bin) {
            const double y = hist.GetBinContent(bin);
            ymin = std::min(ymin, y);
            ymax = std::max(ymax, y);
            if (y > 0.0) minPositive = std::min(minPositive, y);
        }
    };

    updateRange(*smOnly);
    for (const auto& entry : curves) {
        updateRange(*entry.full);
        if (showLinear) updateRange(*entry.linear);
    }

    if (logY && !std::isfinite(minPositive)) {
        throw std::runtime_error("No positive yields to draw on a log axis.");
    }

    const double span = std::max(1.0, ymax - ymin);
    smOnly->SetMinimum(logY ? 0.5 * minPositive : ymin - 0.08 * span);
    smOnly->SetMaximum(logY ? 10.0 * ymax : ymax + 0.30 * span);
    smOnly->SetTitle("");
    smOnly->SetLineColor(kBlack);
    smOnly->SetLineStyle(1);
    smOnly->SetLineWidth(3);
    smOnly->GetYaxis()->SetTitle("Events / bin");

    TCanvas canvas("eftTemplates", "SM and EFT signal templates", 1200, 750);
    canvas.SetTicks();
    canvas.SetLogy(logY);
    canvas.SetLeftMargin(0.12);

    TLegend legend(0.14, showLinear ? 0.65 : 0.73, 0.91, 0.89);
    legend.SetNColumns(3);
    legend.SetBorderSize(0);
    legend.SetFillStyle(0);
    legend.SetTextSize(0.026);
    legend.AddEntry(smOnly.get(), "SM", "l");

    smOnly->Draw("HIST");
    for (const auto& entry : curves) {
        entry.full->Draw("HIST SAME");
        legend.AddEntry(entry.full.get(),
                        Form("%s: SM + Int + Quad", entry.op.c_str()), "l");
        if (showLinear) {
            entry.linear->Draw("HIST SAME");
            legend.AddEntry(entry.linear.get(),
                            Form("%s: SM + Int", entry.op.c_str()), "l");
        }
    }
    smOnly->Draw("HIST SAME");
    legend.Draw();
    canvas.RedrawAxis();

    const TString output = Form("eft_templates_%d_c%g_ref%g_%s%s",
                                variable, c, cRef, logY ? "log" : "linear",
                                showLinear ? "_with_interference" : "");
    canvas.SaveAs((output + ".pdf").Data());
    canvas.SaveAs((output + ".png").Data());
}
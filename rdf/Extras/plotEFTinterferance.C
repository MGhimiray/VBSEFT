// One plot per operator and variable. Requires ROOT 6.
// All: root -l -b -q 'plotEFTinterferenceSeparate.C(1000,"0000",2027)'
// One: root -l -b -q 'plotEFTinterferenceSeparate.C(1000,"0000",2027,"M0","sswwvbssel_dphijj")'
// Optional arguments: operator (ALL), variable (ALL), base input directory,
// luminosity (308 fb^-1), applyOldSignConvention (true).
// Edit oldvalue/newvalue/sign in the operator table to change benchmarks.
// All variables use the target coefficient, including angular variables.
#include <TFile.h>
#include <TH1.h>
#include <TCanvas.h>
#include <TLine.h>
#include <TLegend.h>
#include <TLatex.h>
#include <TStyle.h>
#include <TString.h>
#include <TSystem.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>
#include <stdexcept>
#include <string>

namespace EFTSeparate {
struct Operator { const char* name; int category; double oldvalue; double newvalue; double sign; int color; };
struct Variable { int fileIndex; const char* name; const char* xlabel; };

// Match the old script: INT scale = sign * newvalue / oldvalue.
// Sign convention comes from shouldFlipEFTInterference(), not its comment.
const std::vector<Operator> operators = {
    {"M0",26,10.,4.0,+1.,kRed+1},
    {"M1",28,15.,6.0,+1.,kBlue+1},
    {"M7",30,15.,9.0,+1.,kGreen+2},
    {"S0",32,15.,6.0,+1.,kMagenta+1},
    {"T0",34, 2.,0.4,+1.,kOrange+7},
    {"T1",36, 1.,0.2,+1.,kCyan+2},
    {"T2",38, 2.,0.7,+1.,kViolet+1}
};

// All 19 unique ROOT file indices in the supplied finalPlot calls.
// Labels retain the input variable names; no logarithm is applied here.
const std::vector<Variable> variables = {
    {112,"sswwvbssel_MT",       "MT [GeV]"},
    {113,"sswwvbssel_M01",      "M01 [GeV]"},
    {114,"sswwvbssel_M1T",      "M1T [GeV]"},
    {115,"sswwvbssel_logMT",    "logMT"},
    {116,"sswwvbssel_logM01",   "logM01"},
    {117,"sswwvbssel_logM1T",   "logM1T"},
    {118,"sswwvbssel_Rpt",      "Rpt"},
    {119,"sswwbvbssel_MT",      "MT [GeV]"},
    {120,"sswwbvbssel_M01",     "M01 [GeV]"},
    {121,"sswwbvbssel_M1T",     "M1T [GeV]"},
    {122,"sswwbvbssel_logMT",   "logMT"},
    {123,"sswwbvbssel_logM01",  "logM01"},
    {124,"sswwbvbssel_logM1T",  "logM1T"},
    {125,"sswwbvbssel_Rpt",     "Rpt"},
    {126,"sswwvbssel_mww",      "M_{ww}"},
    {22, "sswwvbssel_mjj",      "m_{jj} [GeV]"},
    {24, "sswwvbssel_detajj",   "#Delta#eta_{jj}"},
    {28, "sswwvbssel_zepvv",    "Zep(V)"},
    {26, "sswwvbssel_dphijj",   "#Delta#phi_{jj}"}
};


void plotOne(const Variable& var, const Operator& op, TFile& source,
             const TString& prefix, double luminosity, bool applyOldSignConvention) {
    const TString key=Form("histo%d",op.category);
    TH1* original=dynamic_cast<TH1*>(source.Get(key));
    if (!original || original->GetDimension()!=1)
        throw std::runtime_error("Missing/invalid " + std::string(key.Data()));
    std::unique_ptr<TH1> h(static_cast<TH1*>(original->Clone(
        Form("%s_INT_%s",var.name,op.name))));
    h->SetDirectory(nullptr);
    const double coefficient=op.newvalue;
    if (!std::isfinite(op.oldvalue) || op.oldvalue==0. ||
        !std::isfinite(coefficient))
        throw std::runtime_error("Invalid oldvalue/newvalue in operator table");
    const double ratio=coefficient/op.oldvalue;
    const double sign=applyOldSignConvention ? op.sign : 1.;
    h->Scale(sign*ratio);
    std::cout << op.name << ": oldvalue=" << op.oldvalue
              << ", newvalue=" << coefficient << ", INT ratio=" << ratio
              << ", sign=" << sign << std::endl;
    for (int b=1;b<=h->GetNbinsX();++b) {
        if (!std::isfinite(h->GetBinContent(b)) ||
            !std::isfinite(h->GetBinError(b)))
            throw std::runtime_error("Non-finite bin content/error");
    }
    const double yield=h->Integral(1,h->GetNbinsX());
    // Linear range follows signed bin contents, without error bars.
    double ymin=0.,ymax=0.;
    for (int b=1;b<=h->GetNbinsX();++b) {
        ymin=std::min(ymin,h->GetBinContent(b));
        ymax=std::max(ymax,h->GetBinContent(b));
    }
    const double span=ymax>ymin ? ymax-ymin : 1.;
    TCanvas canvas(Form("c_%s_%s",var.name,op.name),var.name,900,800);
    canvas.SetLeftMargin(.16); canvas.SetRightMargin(.05);
    canvas.SetBottomMargin(.13); canvas.SetTopMargin(.08);
    canvas.SetFillColor(0); canvas.SetFrameFillColor(0);
    canvas.SetLogy(0); canvas.SetTicks(1,1);
    h->SetTitle(""); h->SetStats(false);
    h->SetLineColor(op.color); h->SetLineWidth(3);
    h->SetMarkerColor(op.color); h->SetMarkerStyle(20); h->SetMarkerSize(.65);
    h->SetMinimum(ymin-.12*span); h->SetMaximum(ymax+.40*span);
    h->GetXaxis()->SetTitle(var.xlabel);
    h->GetYaxis()->SetTitle("Interference events / bin");
    for (TAxis* axis : {h->GetXaxis(),h->GetYaxis()}) {
        axis->SetTitleFont(42); axis->SetLabelFont(42);
        axis->SetTitleSize(.045); axis->SetLabelSize(.038);
    }
    h->GetYaxis()->SetTitleOffset(1.7);
    h->Draw("HIST");
    TLine zero(h->GetXaxis()->GetXmin(),0.,h->GetXaxis()->GetXmax(),0.);
    zero.SetLineStyle(2); zero.SetLineColor(kGray+2); zero.Draw();
    // CMS-style header: luminosity is display metadata, not a yield rescaling.
    TLatex label; label.SetNDC(); label.SetTextFont(42);
    label.SetTextAlign(31); label.SetTextSize(.039);
    label.DrawLatex(.95,.945,Form("Run 3, %g fb^{-1} (13.6 TeV)",luminosity));
    label.SetTextAlign(11); label.SetTextFont(61); label.SetTextSize(.055);
    label.DrawLatex(.19,.855,"CMS");
    TLegend legend(.40,.795,.93,.87);
    legend.SetBorderSize(0); legend.SetFillStyle(0);
    legend.SetTextFont(42); legend.SetTextSize(.032);
    legend.AddEntry(h.get(),
    Form("f_{%s}/#Lambda^{4} = %g TeV^{-4} (Int.)",
         op.name, op.newvalue),
    "l"
);
    legend.Draw();
    canvas.RedrawAxis();
    canvas.SaveAs(prefix+".pdf"); canvas.SaveAs(prefix+".png");
    TFile result(prefix+".root","RECREATE");
    if (result.IsZombie()) throw std::runtime_error("Cannot write ROOT output");
    h->Write(); canvas.Write(); result.Close();
    std::cout << "SAVED " << prefix << "  signed yield = " << yield << '\n';
}
} // namespace EFTSeparate

void plotEFTinterferance(
    int whichCondorJob=1000, const char* cutoff="0000", int year=2027,
    const char* selectedOperator="ALL", const char* selectedVariable="ALL",
    const char* base="/mnt/home/mghimiray/VBSStudies/Outputs_EFT/fakerrate/50GeV",
    double luminosity=308., bool applyOldSignConvention=true
) {
    using namespace EFTSeparate;
    const TString opSelection(selectedOperator), varSelection(selectedVariable);
    bool validOp=opSelection=="ALL",validVar=varSelection=="ALL";
    for (const auto& op:operators) if (opSelection==op.name) validOp=true;
    for (const auto& var:variables) if (varSelection==var.name) validVar=true;
    if (!validOp || !validVar) {
        std::cerr << "Unknown selection. Operators: ALL";
        for (const auto& op:operators) std::cerr << " " << op.name;
        std::cerr << "\nVariables: ALL\n";
        for (const auto& var:variables) std::cerr << "  " << var.name << '\n';
        return;
    }
    if (!std::isfinite(luminosity) || luminosity<0.) {
        std::cerr << "Choose a finite nonnegative luminosity.\n"; return;
    }
    gStyle->SetOptStat(0);
    const TString outdir=Form("%s/%d/%s/plots/interference_separate_CMS/%d/operator_benchmarks_%s",
        base,whichCondorJob,cutoff,year,
        applyOldSignConvention ? "oldSigns" : "rawSigns");
    gSystem->mkdir(outdir,true);
    if (gSystem->AccessPathName(outdir)) {
        std::cerr << "Cannot create output directory: " << outdir << '\n'; return;
    }
    std::cout << "Saving plots to: " << outdir << '\n';
    int requested=0,succeeded=0;
    for (const auto& var:variables) {
        if (varSelection!="ALL" && varSelection!=var.name) continue;
        const TString input=Form("%s/%d/%s/merge2/fillhisto_sswwAnalysis%d_%d_%d.root",
            base,whichCondorJob,cutoff,whichCondorJob,year,var.fileIndex);
        std::unique_ptr<TFile> source(TFile::Open(input));
        for (const auto& op:operators) {
            if (opSelection!="ALL" && opSelection!=op.name) continue;
            ++requested;
            try {
                if (!source || source->IsZombie())
                    throw std::runtime_error("Cannot open " + std::string(input.Data()));
                const TString operatorDir=outdir+"/"+op.name;
                gSystem->mkdir(operatorDir,true);
                if (gSystem->AccessPathName(operatorDir))
                    throw std::runtime_error("Cannot create operator directory");
                plotOne(var,op,*source,operatorDir+"/"+var.name+"_"+op.name+Form("_c%g",op.newvalue),
                        luminosity,applyOldSignConvention);
                ++succeeded;
            } catch(const std::exception& e) {
                std::cerr << "SKIPPED " << var.name << " / " << op.name
                          << ": " << e.what() << '\n';
            }
        }
    }
    std::cout << "Completed " << succeeded << "/" << requested
              << " plots. Output: " << outdir << std::endl;
}
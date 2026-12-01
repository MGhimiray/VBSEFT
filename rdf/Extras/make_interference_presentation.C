#include <TCanvas.h>
#include <TPad.h>
#include <TFile.h>
#include <TKey.h>
#include <TLatex.h>
#include <TSystem.h>
#include <TString.h>
#include <TROOT.h>

#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace EFTPresentation {

struct Operator {
    const char* name;
    const char* coefficient;
};

struct Group {
    const char* selection;
    std::vector<std::string> variables;
};

const std::vector<Operator> operators = {
    {"M0", "4"},
    {"M1", "6"},
    {"M7", "9"},
    {"S0", "6"},
    {"T0", "0.4"},
    {"T1", "0.2"},
    {"T2", "0.7"}
};

const std::vector<Group> groups = {
    {
        "sswwvbssel",
        {
            "MT", "M01", "M1T",
            "logMT", "logM01", "logM1T",
            "Rpt", "mww", "mjj",
            "detajj", "zepvv", "dphijj"
        }
    }
};

// ROOT files produced by the interference plotting macro.
std::string plotPath(
    const std::string& input,
    const Operator& op,
    const Group& group,
    const std::string& variable
) {
    return input + "/" + op.name + "/"
         + group.selection + "_" + variable + "_"
         + op.name + "_c" + op.coefficient + ".root";
}

// Check whether a ROOT file contains a saved canvas.
bool hasCanvas(TFile& file)
{
    TIter next(file.GetListOfKeys());

    while (TKey* key = static_cast<TKey*>(next())) {
        if (std::string(key->GetClassName()) == "TCanvas") {
            return true;
        }
    }

    return false;
}

// Read the saved canvas without assuming its object name.
TCanvas* readCanvas(TFile& file)
{
    TIter next(file.GetListOfKeys());

    while (TKey* key = static_cast<TKey*>(next())) {
        if (std::string(key->GetClassName()) == "TCanvas") {
            return dynamic_cast<TCanvas*>(
                file.Get(key->GetName())
            );
        }
    }

    return nullptr;
}

TString absolutePath(const char* value)
{
    TString path(value);
    gSystem->ExpandPathName(path);

    if (!path.BeginsWith("/")) {
        path = TString(gSystem->WorkingDirectory())
             + "/" + path;
    }

    return path;
}

// Avoid std::max() and signed/unsigned dimension mismatches.
double canvasAspect(TCanvas& canvas)
{
    double width  = static_cast<double>(canvas.GetWw());
    double height = static_cast<double>(canvas.GetWh());

    if (width <= 0.0)  width  = 1000.0;
    if (height <= 0.0) height = 750.0;

    return width / height;
}

} // namespace EFTPresentation


void make_interference_presentation(
    const char* inputDirectory =
        "/mnt/home/mghimiray/VBSStudies/Outputs_EFT/"
        "fakerrate/50GeV/1014/0000/plots/"
        "interference_separate_CMS/2027/"
        "operator_benchmarks_oldSigns",

    const char* outputPDF =
        "/mnt/home/mghimiray/VBSStudies/VBSEFTII/"
        "MitAnalysisRunIII/rdf/Extras/"
        "interference_presentation1014.pdf",

    int plotsPerPage = 4,
    const char* selectedOperator = "ALL"
) {
    using namespace EFTPresentation;

    if (plotsPerPage != 1 &&
        plotsPerPage != 2 &&
        plotsPerPage != 4) {

        std::cerr
            << "plotsPerPage must be 1, 2, or 4.\n";
        return;
    }

    std::vector<Operator> selected;

    for (const auto& op : operators) {
        if (std::string(selectedOperator) == "ALL" ||
            std::string(selectedOperator) == op.name) {

            selected.push_back(op);
        }
    }

    if (selected.empty()) {
        std::cerr << "Unknown operator: "
                  << selectedOperator << std::endl;
        return;
    }

    const TString input = absolutePath(inputDirectory);

    const TString output =
        std::string(outputPDF).empty()
        ? input + "/interference_presentation.pdf"
        : absolutePath(outputPDF);

    if (!output.EndsWith(".pdf")) {
        std::cerr
            << "Output filename must end in .pdf\n";
        return;
    }

    // --------------------------------------------------------
    // Validate every input before creating the PDF.
    // --------------------------------------------------------

    int missing = 0;

    for (const auto& op : selected) {
        for (const auto& group : groups) {
            for (const auto& variable : group.variables) {

                const std::string path = plotPath(
                    input.Data(),
                    op,
                    group,
                    variable
                );

                std::unique_ptr<TFile> file(
                    TFile::Open(path.c_str(), "READ")
                );

                if (!file ||
                    file->IsZombie() ||
                    !hasCanvas(*file)) {

                    std::cerr
                        << "Missing/unreadable ROOT canvas: "
                        << path << std::endl;

                    ++missing;
                }
            }
        }
    }

    if (missing > 0) {
        std::cerr
            << "Stopped: " << missing
            << " ROOT files are missing or contain no canvas.\n"
            << "No PDF created.\n";
        return;
    }

    gSystem->mkdir(
        gSystem->DirName(output.Data()),
        true
    );

    if (gSystem->AccessPathName(
            gSystem->DirName(output.Data()),
            kWritePermission)) {

        std::cerr
            << "Cannot write to output directory: "
            << gSystem->DirName(output.Data())
            << std::endl;

        return;
    }

    const Bool_t previousBatch = gROOT->IsBatch();
    gROOT->SetBatch(kTRUE);

    TCanvas presentation(
        "eft_presentation",
        "EFT interference presentation",
        1600,
        1000
    );

    presentation.SetFillColor(kWhite);
    presentation.SetBorderMode(0);

    // Open the multipage PDF without inserting a blank page.
    presentation.Print(output + "[");

    TLatex text;
    text.SetNDC();
    text.SetTextFont(42);

    // --------------------------------------------------------
    // Title page
    // --------------------------------------------------------

    presentation.cd();

    text.SetTextAlign(22);
    text.SetTextSize(0.052);

    text.DrawLatex(
        0.5,
        0.65,
        "Same-sign WW EFT interference"
    );

    text.SetTextSize(0.032);

    text.DrawLatex(
        0.5,
        0.54,
        "Run 3, 308 fb^{-1} (13.6 TeV)"
    );

    text.DrawLatex(
        0.5,
        0.45,
        "Separate operators and variables"
    );

    text.DrawLatex(
        0.5,
        0.36,
        "Unnormalized interference contributions"
    );

    presentation.Modified();
    presentation.Update();
    presentation.Print(output);

    int pages = 1;
    int plots = 0;
    bool failed = false;

    // --------------------------------------------------------
    // Plot pages
    // --------------------------------------------------------

    for (const auto& op : selected) {
        if (failed) break;

        for (const auto& group : groups) {
            if (failed) break;

            const int numberOfVariables =
                static_cast<int>(group.variables.size());

            for (int start = 0;
                 start < numberOfVariables;
                 start += plotsPerPage) {

                presentation.Clear();
                presentation.cd();

                // Page heading.
                text.SetTextAlign(12);
                text.SetTextSize(0.032);

                text.DrawLatex(
                    0.025,
                    0.96,
                    Form(
                        "%s interference: "
                        "f_{%s}/#Lambda^{4} = %s TeV^{-4}",
                        op.name,
                        op.name,
                        op.coefficient
                    )
                );

                text.SetTextSize(0.023);

                text.DrawLatex(
                    0.025,
                    0.915,
                    group.selection
                );

                text.SetTextAlign(32);

                text.DrawLatex(
                    0.975,
                    0.915,
                    Form("Page %d", pages + 1)
                );

                const int columns =
                    plotsPerPage == 1 ? 1 : 2;

                const int rows =
                    plotsPerPage == 4 ? 2 : 1;

                const double left   = 0.015;
                const double right  = 0.985;
                const double bottom = 0.025;
                const double top    = 0.88;

                const double cellWidth =
                    (right - left) / columns;

                const double cellHeight =
                    (top - bottom) / rows;

                const int remaining =
                    numberOfVariables - start;

                const int plotsOnPage =
                    remaining < plotsPerPage
                    ? remaining
                    : plotsPerPage;

                // Keep source files open until this page is printed.
                std::vector<std::unique_ptr<TFile>>
                    sourceFiles;

                for (int i = 0; i < plotsOnPage; ++i) {

                    const std::string path = plotPath(
                        input.Data(),
                        op,
                        group,
                        group.variables[start + i]
                    );

                    std::unique_ptr<TFile> file(
                        TFile::Open(path.c_str(), "READ")
                    );

                    TCanvas* sourceCanvas = nullptr;

                    if (file && !file->IsZombie()) {
                        sourceCanvas = readCanvas(*file);
                    }

                    if (!sourceCanvas) {
                        std::cerr
                            << "Cannot load canvas: "
                            << path << std::endl;

                        failed = true;
                        break;
                    }

                    const int column = i % columns;
                    const int row    = i / columns;

                    const double x =
                        left + column * cellWidth;

                    const double y =
                        top - (row + 1) * cellHeight;

                    // Preserve the original canvas aspect ratio.
                    const double sourceRatio =
                        canvasAspect(*sourceCanvas);

                    const double pageRatio =
                        canvasAspect(presentation);

                    double width =
                        cellWidth - 0.012;

                    double height =
                        width * pageRatio / sourceRatio;

                    if (height > cellHeight - 0.012) {
                        height = cellHeight - 0.012;

                        width =
                            height * sourceRatio / pageRatio;
                    }

                    presentation.cd();

                    TPad* pad = new TPad(
                        Form("plot_%d_%d", pages, i),
                        "",
                        x + (cellWidth - width) / 2.0,
                        y + (cellHeight - height) / 2.0,
                        x + (cellWidth + width) / 2.0,
                        y + (cellHeight + height) / 2.0
                    );

                    pad->SetFillColor(kWhite);
                    pad->SetBorderMode(0);
                    pad->SetMargin(0, 0, 0, 0);

                    pad->Draw();
                    pad->cd();

                    // Clone native ROOT graphics into the slide pad.
                    // No TImage or PNG-to-PDF conversion is used.
                    sourceCanvas->DrawClonePad();

                    sourceFiles.push_back(
                        std::move(file)
                    );
                }

                if (!failed) {
                    presentation.cd();
                    presentation.Modified();
                    presentation.Update();
                    presentation.Print(output);

                    plots += plotsOnPage;
                    ++pages;
                }

                // Remove cloned pads before closing source files.
                presentation.Clear();
                sourceFiles.clear();

                if (failed) break;
            }
        }
    }

    // Close the multipage PDF.
    presentation.Print(output + "]");

    gROOT->SetBatch(previousBatch);

    if (failed) {
        std::cerr
            << "Stopped early. Partial PDF: "
            << output << std::endl;
        return;
    }

    std::cout
        << "\nCreated: " << output
        << "\nIncluded " << plots
        << " plots on " << pages
        << " pages.\n";
}
#include <TFile.h>
#include <TH1.h>
#include <TString.h>

#include <iomanip>
#include <iostream>

// root -l -b -q 'printSSWWYields.C(1022,"0000",2027)' > ssww_yields_1022_2027.txt

void printSSWWYields(int job = 1022,
                     const char* cutoff = "0000",
                     int year = 2027,
                     bool printBins = true,
                     bool printSRData = false)
{
    struct Plot {
        int fileIndex;
        const char* label;
        bool isSR;
    };

    const Plot plots[] = {
        {112, "SR MT",           true},
        {113, "SR M01",          true},
        {114, "SR M1T",          true},
        {115, "SR logMT",        true},
        {116, "SR logM01",       true},
        {117, "SR logM1T",       true},
        {118, "SR log10 Rpt",    true},
        {119, "b-tag CR MT",     false},
        {120, "b-tag CR M01",    false},
        {121, "b-tag CR M1T",    false},
        {122, "b-tag CR logMT",  false},
        {123, "b-tag CR logM01", false},
        {124, "b-tag CR logM1T", false},
        {125, "b-tag CR log10 Rpt", false},
        {22,  "SR mjj",          true},
        {24,  "SR DeltaEta_jj",  true},
        {28,  "SR Zep(V)",       true},
        {26,  "SR DeltaPhi_jj",  true}
    };

    struct Category {
    int histIndex;
    const char* label;
    double divisor;
};

    const double cM0 = 10.0;
    const double cM1 = 15.0;
    const double cM7 = 15.0;
    const double cS0 = 15.0;
    const double cT0 = 2.0;
    const double cT1 = 1.0;
    const double cT2 = 2.0;
    
    const Category categories[] = {
        { 6, "EWKSSWW", 1.0},
        { 7, "QCDSSWW", 1.0},
        { 0, "Data",    1.0},
    
        {26, "M0_Int",  cM0}, {27, "M0_Quad", cM0 * cM0},
        {28, "M1_Int",  cM1}, {29, "M1_Quad", cM1 * cM1},
        {30, "M7_Int",  cM7}, {31, "M7_Quad", cM7 * cM7},
        {32, "S0_Int",  cS0}, {33, "S0_Quad", cS0 * cS0},
        {34, "T0_Int",  cT0}, {35, "T0_Quad", cT0 * cT0},
        {36, "T1_Int",  cT1}, {37, "T1_Quad", cT1 * cT1},
        {38, "T2_Int",  cT2}, {39, "T2_Quad", cT2 * cT2}
    };



    constexpr auto nCategories = sizeof(categories) / sizeof(categories[0]);

    for (const auto& plot : plots) {
        const TString path = TString::Format(
            "/mnt/home/mghimiray/VBSStudies/Outputs_EFT/fakerrate/"
            "50GeV/%d/%s/merge2/fillhisto_sswwAnalysis%d_%d_%d.root",
            job, cutoff, job, year, plot.fileIndex);

        TFile file(path.Data(), "READ");
        if (file.IsZombie()) {
            std::cerr << "Cannot open " << path.Data() << '\n';
            continue;
        }

        const TH1* histograms[nCategories] = {};
        const TH1* reference = nullptr;

        for (unsigned int i = 0; i < nCategories; ++i) {
            const int index = categories[i].histIndex;
            if (index == 0 && plot.isSR && !printSRData) continue;

            const TString name = TString::Format("histo%d", index);
            const auto* hist = file.Get<TH1>(name.Data());
            if (!hist || hist->GetDimension() != 1) {
                std::cerr << plot.label << " | " << name.Data()
                          << " missing or not 1D\n";
                continue;
            }

            histograms[i] = hist;
            if (!reference) reference = hist;
        }

        if (!reference) continue;

        const int nBins = reference->GetNbinsX();
        const auto* axis = reference->GetXaxis();
        bool commonBinning = true;

        for (const auto* hist : histograms) {
            if (!hist) continue;
            if (hist->GetNbinsX() != nBins) {
                commonBinning = false;
                break;
            }
            for (int bin = 1; bin <= nBins + 1; ++bin) {
                if (hist->GetXaxis()->GetBinLowEdge(bin) != axis->GetBinLowEdge(bin)) {
                    commonBinning = false;
                    break;
                }
            }
        }

        std::cout << "\n# " << plot.label << " | file " << plot.fileIndex
                  << " | year " << year << " | EFT cutoff " << cutoff << '\n';
        std::cout << "bin\tlow_edge\thigh_edge";
        for (const auto& category : categories) {
            std::cout << '\t' << category.label;
        }
        std::cout << '\n' << std::setprecision(8);

        if (printBins && !commonBinning) {
            std::cerr << plot.label
                      << " | category bin edges differ, printing totals only\n";
        }

        const auto printYields = [&](int bin) {
            for (unsigned int i = 0; i < nCategories; ++i) {
                const auto* hist = histograms[i];
                std::cout << '\t';
                if (categories[i].histIndex == 0 && plot.isSR && !printSRData) {
                    std::cout << "BLINDED";
                } else if (!hist) {
                    std::cout << "NA";
                 } else {
                     const double yield = (bin == 0)
                         ? hist->Integral(1, hist->GetNbinsX())
                         : hist->GetBinContent(bin);
                 
                     std::cout << yield / categories[i].divisor;
                 }
             }
            std::cout << '\n';
        };

        if (printBins && commonBinning) {
            for (int bin = 1; bin <= nBins; ++bin) {
                std::cout << bin << '\t' << axis->GetBinLowEdge(bin)
                          << '\t' << axis->GetBinUpEdge(bin);
                printYields(bin);
            }
        }

        std::cout << "TOTAL\t\t";
        printYields(0);
    }
}

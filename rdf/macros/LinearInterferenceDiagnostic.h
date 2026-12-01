#ifndef LINEAR_INTERFERENCE_DIAGNOSTIC_H
#define LINEAR_INTERFERENCE_DIAGNOSTIC_H

#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// Diagnostic: remove I only if S + coefficientToCheck * I < 0.
// H supplies the TH1D interface. Backgrounds are not part of this check.
// This preserves existing bin errors; it does not repair EFT MC covariance.
template<class H> class LinearInterferenceDiagnostic {
 public:
  LinearInterferenceDiagnostic(H* sm, H* full, H* quad,
                              double coefficientToCheck = 1.0)
      : coefficientToCheck_(coefficientToCheck), nominal_{{sm, full, quad}} {
    if (!std::isfinite(coefficientToCheck_))
      throw std::runtime_error("The diagnostic check coefficient must be finite");
    for (H* h : nominal_)
      if (!h) throw std::runtime_error("Missing nominal AAC template");
    n_ = sm->GetNbinsX();
    for (int k=0; k<3; ++k) {
      if (nominal_[k]->GetNbinsX()!=n_)
        throw std::runtime_error("AAC bin counts differ");
      for (int b=1; b<=n_; ++b) {
        values_[k].push_back(nominal_[k]->GetBinContent(b));
      }
    }
  }

  // Register only final shapes that will be written. Missing components of
  // a nuisance use the ORIGINAL nominal histogram, exactly as Combine does.
  void add(int component, H* h) {
    if (!h) return;
    const std::string prefix=std::string(nominal_[component]->GetName())+"_";
    const std::string name=h->GetName();
    if (name.compare(0,prefix.size(),prefix)!=0)
      throw std::runtime_error("Unexpected AAC shape name: "+name);
    const std::string suffix=name.substr(prefix.size());
    if (suffix.size()<2 ||
        !(endsWith(suffix,"Up") || endsWith(suffix,"Down")))
      throw std::runtime_error("Expected Up/Down AAC shape: "+name);
    if (h->GetNbinsX()!=n_)
      throw std::runtime_error("AAC variation bin counts differ");
    shapes_[suffix][component]=h;
  }

  // Caller owns the returned companion histograms and writes them once.
  std::vector<H*> apply(const std::string& csvPath) {
    std::ofstream audit(csvPath);
    if (!audit) throw std::runtime_error("Cannot open clipping audit: "+csvPath);
    audit << "variation,root_bin,sm,full_before,quad,linear_before,linear_after,full_after,check_coefficient,sm_linear_before,sm_linear_after\n"
          << std::setprecision(17);
    std::vector<H*> companions;
    for (auto& item : shapes_) {
      auto& triplet=item.second;
      if (!triplet[1]) {
        const std::string name=std::string(nominal_[1]->GetName())+"_"+item.first;
        H* h=static_cast<H*>(nominal_[1]->Clone(name.c_str()));
        h->SetDirectory(nullptr);
        triplet[1]=h;
        companions.push_back(h);
      }
      project(triplet,item.first,audit);
      const std::string& suffix=item.first;
      enabledNuisances_.insert(suffix.substr(0,suffix.size()-(endsWith(suffix,"Up")?2:4)));
    }
    project(nominal_,"nominal",audit);
    return companions;
  }

  // Enable full-template companions on the same nuisance as sm/quad.
  // Process-specific QCD/PS names therefore retain their correlations.
  void updateCard(const std::string& path, const std::string& fullProcess) const {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot read diagnostic card");
    std::vector<std::string> lines;
    std::string line;
    int column=-1;
    while (std::getline(input,line)) {
      lines.push_back(line);
      std::istringstream stream(line);
      std::vector<std::string> tokens;
      for (std::string t; stream>>t;) tokens.push_back(t);
      if (!tokens.empty() && tokens[0]=="process")
        for (std::size_t j=1;j<tokens.size();++j)
          if (tokens[j]==fullProcess) column=static_cast<int>(j-1);
    }
    input.close();
    if (column<0) throw std::runtime_error("Combined AAC process absent from card");
    std::ofstream output(path);
    if (!output) throw std::runtime_error("Cannot update diagnostic card");
    for (const auto& original: lines) {
      std::istringstream stream(original);
      std::vector<std::string> tokens;
      for (std::string t;stream>>t;) tokens.push_back(t);
      if (tokens.size()>2 && tokens[1]=="shape" && enabledNuisances_.count(tokens[0])) {
        if (tokens.size()<=static_cast<std::size_t>(column+2))
          throw std::runtime_error("Malformed shape row in diagnostic card");
        tokens[column+2]="1.0";
        for (std::size_t j=0;j<tokens.size();++j)
          output << (j?" ":"") << tokens[j];
        output << '\n';
      } else output << original << '\n';
    }
  }

 private:
  static bool endsWith(const std::string& s,const std::string& end) {
    return s.size()>=end.size() && s.compare(s.size()-end.size(),end.size(),end)==0;
  }
  void project(const std::array<H*,3>& hist,const std::string& label,std::ostream& audit) {
    for (int b=1;b<=n_;++b) {
      double v[3];
      for (int k=0;k<3;++k) {
        v[k]=hist[k]?hist[k]->GetBinContent(b):values_[k][b-1];
        if (!std::isfinite(v[k])) throw std::runtime_error("Nonfinite AAC bin");
      }
      const double linear=v[1]-v[0]-v[2];
      const double smLinear=v[0]+coefficientToCheck_*linear;
      if (!std::isfinite(smLinear))
        throw std::runtime_error("Nonfinite SM-plus-linear prediction");
      if (smLinear<0) {
        // Only the combined template changes. S and Q are preserved.
        // Existing errors stay fixed to isolate this diagnostic intervention.
        const double error=hist[1]->GetBinError(b);
        hist[1]->SetBinContent(b,v[0]+v[2]);
        hist[1]->SetBinError(b,error);
        audit << label << ',' << b << ',' << v[0] << ',' << v[1] << ',' << v[2]
              << ',' << linear << ",0," << v[0]+v[2]
              << ',' << coefficientToCheck_ << ',' << smLinear << ',' << v[0] << '\n';
      }
    }
  }
  int n_=0;
  double coefficientToCheck_;
  std::array<H*,3> nominal_;
  std::array<std::vector<double>,3> values_;
  std::map<std::string,std::array<H*,3>> shapes_;
  std::set<std::string> enabledNuisances_;
};
#endif

#!/bin/bash
# to run: ./run_makeEFTDataCards.sh 1012

export theOption=$2
#export theAna=sswwAnalysis$1
#export variable=$1

source /mnt/home/mghimiray/VBSStudies/cmsstyle/cmsstyle/scripts/setup_cmstyle

for variable in 1027; do
  theAna=sswwAnalysis$variable

  for cutoff in 0000; do
    input=/mnt/home/mghimiray/VBSStudies/Outputs_EFT/fakerrate/50GeV/${variable}/${cutoff}/merge1/

    for year in 20220 20221 20230 20231 20240 20250; do

      root -l -q -b makeEFTDatacards.C'(0,0,"'${input}'","'${theAna}'",'"${year}"',"M0",10, '"${cutoff}"', '"${variable}"')'
      root -l -q -b makeEFTDatacards.C'(0,1,"'${input}'","'${theAna}'",'"${year}"',"M0",10, '"${cutoff}"', '"${variable}"')'

      root -l -q -b makeEFTDatacards.C'(0,0,"'${input}'","'${theAna}'",'"${year}"',"M1",15, '"${cutoff}"', '"${variable}"')'
      root -l -q -b makeEFTDatacards.C'(0,1,"'${input}'","'${theAna}'",'"${year}"',"M1",15, '"${cutoff}"', '"${variable}"')'

      root -l -q -b makeEFTDatacards.C'(0,0,"'${input}'","'${theAna}'",'"${year}"',"M7",15, '"${cutoff}"', '"${variable}"')'
      root -l -q -b makeEFTDatacards.C'(0,1,"'${input}'","'${theAna}'",'"${year}"',"M7",15, '"${cutoff}"', '"${variable}"')'

      root -l -q -b makeEFTDatacards.C'(0,0,"'${input}'","'${theAna}'",'"${year}"',"S0",15, '"${cutoff}"', '"${variable}"')'
      root -l -q -b makeEFTDatacards.C'(0,1,"'${input}'","'${theAna}'",'"${year}"',"S0",15, '"${cutoff}"', '"${variable}"')'

      root -l -q -b makeEFTDatacards.C'(0,0,"'${input}'","'${theAna}'",'"${year}"',"T0",2, '"${cutoff}"', '"${variable}"')'
      root -l -q -b makeEFTDatacards.C'(0,1,"'${input}'","'${theAna}'",'"${year}"',"T0",2, '"${cutoff}"', '"${variable}"')'

      root -l -q -b makeEFTDatacards.C'(0,0,"'${input}'","'${theAna}'",'"${year}"',"T1",1, '"${cutoff}"', '"${variable}"')'
      root -l -q -b makeEFTDatacards.C'(0,1,"'${input}'","'${theAna}'",'"${year}"',"T1",1, '"${cutoff}"', '"${variable}"')'

      root -l -q -b makeEFTDatacards.C'(0,0,"'${input}'","'${theAna}'",'"${year}"',"T2",2, '"${cutoff}"', '"${variable}"')'
      root -l -q -b makeEFTDatacards.C'(0,1,"'${input}'","'${theAna}'",'"${year}"',"T2",2, '"${cutoff}"', '"${variable}"')'

    done
  done
done

#pragma once

namespace leadline::s57
{
// S-57 3.1 Part 3 §7 and Annex A.4.2, EN binary fields.
struct Description
{
  const char *tag;
  const char *control;
  const char *name;
  const char *labels;
  const char *format;
};

inline constexpr Description kSchema[] = {
    {"0001", "0500;&   ", "ISO 8211 Record Identifier", "", "(b12)"},
    {"DSID", "1600;&   ", "Data Set Identification",
     "RCNM!RCID!EXPP!INTU!DSNM!EDTN!UPDN!UADT!ISDT!STED!PRSP!PSDN!PRED!PROF!AGEN!COMT",
     "(b11,b14,2b11,3A,2A(8),R(4),b11,2A,b11,b12,A)"},
    {"DSSI", "1600;&   ", "Data Set Structure Information", "DSTR!AALL!NALL!NOMR!NOCR!NOGR!NOLR!NOIN!NOCN!NOED!NOFA",
     "(3b11,8b14)"},
    {"DSPM", "1600;&   ", "Data Set Parameter", "RCNM!RCID!HDAT!VDAT!SDAT!CSCL!DUNI!HUNI!PUNI!COUN!COMF!SOMF!COMT",
     "(b11,b14,3b11,b14,4b11,2b14,A)"},
    {"VRID", "1600;&   ", "Vector Record Identifier", "RCNM!RCID!RVER!RUIN", "(b11,b14,b12,b11)"},
    {"ATTV", "2600;&   ", "Vector Record Attribute", "*ATTL!ATVL", "(b12,A)"},
    {"VRPT", "2000;&   ", "Vector Record Pointer", "*NAME!ORNT!USAG!TOPI!MASK", "(B(40),4b11)"},
    {"SG2D", "2200;&   ", "2-D Coordinate", "*YCOO!XCOO", "(2b24)"},
    {"FRID", "1600;&   ", "Feature Record Identifier", "RCNM!RCID!PRIM!GRUP!OBJL!RVER!RUIN", "(b11,b14,2b11,2b12,b11)"},
    {"FOID", "1600;&   ", "Feature Object Identifier", "AGEN!FIDN!FIDS", "(b12,b14,b12)"},
    {"ATTF", "2600;&   ", "Feature Record Attribute", "*ATTL!ATVL", "(b12,A)"},
    {"FSPT", "2000;&   ", "Feature to Spatial Pointer", "*NAME!ORNT!USAG!MASK", "(B(40),3b11)"},
};
} // namespace leadline::s57

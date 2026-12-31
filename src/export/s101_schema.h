#pragma once

namespace leadline::s101
{
// S-101 2.0 Annex B.5 and S-100 5.2 Part 10a, in DDR preorder.
struct Description
{
  const char *tag;
  const char *parent;
  const char *controls;
  const char *labels;
  const char *format;
  const char *name;
};

inline constexpr Description kSchema[] = {
    {"DSID", "", "3600;&%/G", "RCNM!RCID!ENSP!ENED!PRSP!PRED!PROF!DSNM!DSTL!DSRD!DSLG!DSAB!DSED\\\\*DSTC",
     "(b11,b14,7A,A(8),3A,(b11))", "Dataset Identification"},
    {"DSSI", "DSID", "1600;&   ", "DCOX!DCOY!DCOZ!CMFX!CMFY!CMFZ!NOIR!NOPN!NOMN!NOCN!NOXN!NOSN!NOFR", "(3b48,10b14)",
     "Dataset Structure Information"},
    {"ATCS", "DSID", "2600;&   ", "*ATCD!ANCD", "(A,b12)", "Attribute Codes"},
    {"ITCS", "DSID", "2600;&   ", "*ITCD!ITNC", "(A,b12)", "Information Type Codes"},
    {"FTCS", "DSID", "2600;&   ", "*FTCD!FTNC", "(A,b12)", "Feature Type Codes"},
    {"IACS", "DSID", "2600;&   ", "*IACD!IANC", "(A,b12)", "Information Association Codes"},
    {"ARCS", "DSID", "2600;&   ", "*ARCD!ARNC", "(A,b12)", "Association Role Codes"},
    {"CSID", "", "1100;&   ", "RCNM!RCID!NCRC", "(b11,b14,b11)", "Coordinate Reference System Record Identifier"},
    {"CRSH", "CSID", "1600;&%/G", "CRIX!CRST!CSTY!CRNM!CRSI!CRSS!SCRI", "(3b11,2A,b11,A)",
     "Coordinate Reference System Header"},
    {"IRID", "", "1100;&   ", "RCNM!RCID!NITC!RVER!RUIN", "(b11,b14,2b12,b11)", "Information Type Record Identifier"},
    {"ATTR", "IRID", "2600;&%/G", "*NATC!ATIX!PAIX!ATIN!ATVL", "(3b12,b11,A)", "Attribute"},
    {"PRID", "", "1100;&   ", "RCNM!RCID!RVER!RUIN", "(b11,b14,b12,b11)", "Point Record Identifier"},
    {"C2IT", "PRID", "1100;&   ", "YCOO!XCOO", "(2b24)", "2-D Integer Coordinate Tuple"},
    {"CRID", "", "1100;&   ", "RCNM!RCID!RVER!RUIN", "(b11,b14,b12,b11)", "Curve Record Identifier"},
    {"INAS", "CRID", "3600;&%/G", "RRNM!RRID!NIAC!NARC!IUIN\\\\*NATC!ATIX!PAIX!ATIN!ATVL",
     "(b11,b14,2b12,b11,(3b12,b11,A))", "Information Association"},
    {"PTAS", "CRID", "2100;&   ", "*RRNM!RRID!TOPI", "(b11,b14,b11)", "Point Association"},
    {"SEGH", "CRID", "1100;&   ", "INTP", "(b11)", "Segment Header"},
    {"C2IL", "SEGH", "2100;&   ", "*YCOO!XCOO", "(2b24)", "2-D Integer Coordinate List"},
    {"SRID", "", "1100;&   ", "RCNM!RCID!RVER!RUIN", "(b11,b14,b12,b11)", "Surface Record Identifier"},
    {"RIAS", "SRID", "2100;&   ", "*RRNM!RRID!ORNT!USAG!RAUI", "(b11,b14,3b11)", "Ring Association"},
    {"FRID", "", "1100;&   ", "RCNM!RCID!NFTC!RVER!RUIN", "(b11,b14,2b12,b11)", "Feature Type Record Identifier"},
    {"FOID", "FRID", "1100;&   ", "AGEN!FIDN!FIDS", "(b12,b14,b12)", "Feature Object Identifier"},
    {"SPAS", "FRID", "2100;&   ", "*RRNM!RRID!ORNT!SMIN!SMAX!SAUI", "(b11,b14,b11,2b14,b11)", "Spatial Association"},
};
} // namespace leadline::s101

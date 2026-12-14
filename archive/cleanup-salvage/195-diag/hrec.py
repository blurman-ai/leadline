p="tools/crossband_bench.cpp"
s=open(p).read()
old="  std::string holdoutPlotPath; // --holdout-plot PATH: deterministic rows for plan crops + sections\n"
assert old in s
s=s.replace(old, old+"  std::string holdoutRecordsPath; // --holdout-records PATH: per-sample hidden-rung deviation rows\n",1)
old='''    else if (arg == "--iso-records" && i + 1 < argc)'''
assert old in s
s=s.replace(old,'''    else if (arg == "--holdout-records" && i + 1 < argc)
    {
      a.holdoutRecordsPath = argv[++i];
    }
'''+old,1)
code=r'''
// Per-sample hidden-rung deviation (#195 local tuning): direction 0 = reconstruction -> hidden rung,
// 1 = hidden rung -> reconstruction (positions fixed on the hidden rung, identical for every variant).
void writeHoldoutRecords(const std::string &path, const StripBenchResult &bench, double stepM)
{
  std::ofstream os(path);
  os << "dir\tbracketed\tx\ty\tdev\tcross\tu\twidth\n";
  for (const StripProbeSample &s : probeStripSamples(bench, stepM))
  {
    os << s.direction << '\t' << (s.bracketed ? 1 : 0) << '\t' << s.x << '\t' << s.y << '\t' << s.devM << '\t' << s.crossM
       << '\t' << s.u << '\t' << s.widthM << '\n';
  }
}

'''
anchor="void writeHoldoutPlot(const std::string &path,"
assert anchor in s
s=s.replace(anchor, code.lstrip("\n")+anchor,1)
old="        writeHoldoutPlot(args.holdoutPlotPath, coarse, mesh, bench, args.variant, args.plotCenterX, args.plotCenterY);\n      }\n"
assert old in s
s=s.replace(old, old+"      if (!args.holdoutRecordsPath.empty())\n      {\n        writeHoldoutRecords(args.holdoutRecordsPath, bench, args.sampleStep);\n      }\n",1)
open(p,"w").write(s)

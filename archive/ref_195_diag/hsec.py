p="tools/crossband_bench.cpp"
s=open(p).read()
old="  std::string sectionPath;    // --section X1 Y1 X2 Y2 PATH: surface + containing-face corners along a line\n"
assert old in s
s=s.replace(old, old+"  std::string holdoutSectionPath; // --holdout-section PATH: same line through the holdout (thinned) mesh\n",1)
old='    else if (arg == "--iso-step" && i + 1 < argc)'
assert old in s
s=s.replace(old,'    else if (arg == "--holdout-section" && i + 1 < argc)\n    {\n      a.holdoutSectionPath = argv[++i];\n    }\n'+old,1)
old="      if (!args.holdoutRecordsPath.empty())\n"
assert old in s
s=s.replace(old,'''      if (!args.holdoutSectionPath.empty())
      {
        Args secArgs = args;
        secArgs.sectionPath = args.holdoutSectionPath;
        writeSection(*bench.mesh, bench.steinerNodes, secArgs);
      }
'''+old,1)
open(p,"w").write(s)

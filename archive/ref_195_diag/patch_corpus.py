p="diag/corpus.sh"
s=open(p).read()
i=s.index("variant_flags() {"); j=s.index("}\n",i)+2
s=s[:i]+"""variant_flags() {
  case $1 in
    naive) echo "--variant naive" ;;
    canonold) echo "--variant canonical --no-tension-ref-originals" ;;
    canonnew) echo "--variant canonical" ;;
    canonnewwarp) echo "--variant canonical --sched-profile-warp" ;;
    *) return 1 ;;
  esac
}
"""+s[j:]
s=s.replace('  TASKS+=("$pair naive" "$pair canonical")','  TASKS+=("$pair naive" "$pair canonold" "$pair canonnew" "$pair canonnewwarp")')
s=s.replace("VARIANTS=naive,canonical","VARIANTS=naive,canonold,canonnew,canonnewwarp")
s=s.replace('timeout 3600 "$BIN"','setarch -R timeout 3600 "$BIN"')
open(p,"w").write(s)

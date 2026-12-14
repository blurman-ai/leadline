# Compare equality of printed coordinates in PLAN. No proximity search.
$2=="SND" && $5==level {sound[$3" "$4]++}
$2=="RECON" {deg[ARGIND,$3" "$4]++; deg[ARGIND,$5" "$6]++}
END {
  for (p in sound) {
    if (sound[p]!=2) {print "check duplicated or unmatched sounding",p; exit 1}
    n++
    a=deg[1,p]+0; b=deg[2,p]+0
    if (a && !b) {lost++;print "lost",p,a,b}
    if (!a && b) {gained++;print "gained",p,a,b}
    if (a && b) common++
  }
  print "level",level,"pins",n+0,"both",common+0,"lost",lost+0,"gained",gained+0
}

#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
p=../../../data-local/inverse
d=$p/wave2_baseline
export LC_ALL=C
# Compare undirected segment multisets. Raw line order can vary between builds.
edges() {
  awk '$2=="RECON" {if($3>$5||($3==$5&&$4>$6))print $5,$6,$3,$4;else print $3,$4,$5,$6}' "$1" | sort
}
cmp <(edges clean.plot) <(edges "$d/JP44MONC_h10_w2_clean.plot")
cmp split.plot JP44MONC_h10_2500.plot
for name in split 4093 4094 pass1 exact; do
  cmp <(grep '^PLAN REF ' clean.plot) <(grep '^PLAN REF ' "$name.plot")
done
paste <(awk '$1==1' clean.tsv) <(awk '$1==1' split.tsv) |
  awk '{if($3!=$11||$4!=$12||NF!=16)exit 1; print $3,$4,$5,$13,$13-$5,$2,$10,$8}' > pairs.txt
awk '{n[$6$7]++; s[$6$7]+=$5; t+=$5}
 END{for(i in n)print "REF flags",i,n[i],"mean change",s[i]/n[i]; print "all",NR,t/NR;
 if(NR!=10586 || n["10"]!=1688 || n["11"]!=5930)exit 1}' pairs.txt
for f in *_2500.plot; do
  name=${f%_2500.plot}
  echo "$name"
  gawk -v level="${name##*_h}" -f pins.awk "$d/${name}_w2_clean.plot" "$f"
  cmp "$f" "${name}_5000.plot"
done
gawk -v level=10 -f pins.awk 4093.plot 4094.plot
for f in clean split pass1 exact 4093 4094 4095 4097; do
  awk '$1==1&&$3==11239.9&&$4==11741.1 {print FILENAME, "A", $5; n++}
       $1==1&&$3==1473.61&&$4==27139 {print FILENAME, "B", $5}
       END{if(n!=1)exit 1}' "$f.tsv"
done
./order "$d"/NO5D1211_h20_{w2_clean,w2_ksplit4}.plot NO5D1211_h20_2500.plot > order.txt
awk 'NR>1&&$2!=0{n[$1" "$8]++} END{for(i in n)print i,n[i]}' order.txt
no="$d/NO5D1211_h20_w2_ksplit4.plot"
"$p/iso_quality" --ref-bbox "$no" <(awk '$2=="RECON"{print $1,$2,$5,$6,$3,$4;next}1' "$no") \
  <(awk '$2!="RECON"' "$no"; echo PLAN RECON 1 1 2 2) "$d/JP44MONC_h10_ps_c1fix.plot" | grep ' RECON '
awk 'NR>1&&$11!="NA"{for(i=0;i<2;i++){
 if(i==1&&$1>=50&&$1<=53)continue
 n[i]++;c[i]+=$5;off[i]+=$6;h[i]+=($11>7?$6:$5);w[i]+=($13>2259.3?$6:$5);best[i]+=($5<$6?$5:$6)}}
 END{print "n on off H4 width oracle fraction";for(i=0;i<2;i++)print n[i],c[i]/n[i],off[i]/n[i],h[i]/n[i],w[i]/n[i],best[i]/n[i],(c[i]-h[i])/(c[i]-best[i])}' "$p/h4_windows.tsv"

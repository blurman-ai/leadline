#!/bin/bash
# Collect all corpus columns into one TSV for the report.
RES=/home/localadm/projects/leadline_glm_enc_breakthrough/backlog/glm/enc_breakthrough/results
printf "pair\tnaive\tdefault\tshallow\tsh_depare\tsh_field\tfield\ttt_iso_naive\ttt_iso_default\n"
for pair in JP34NC8G__JP54NC8H JP34NC8G__JP54NC8J GR3CFQQK__GR5QQK01 GR3CFQQK__GR5QQK08 GR4APP12__GR5V6K02 GR4APP12__GR5V6K03 NO3B1208__NO5D1211 NO3B1208__NO5D1311 NO3B1208__NO5E1209 AU439145__AU5CPT01 AU439145__AU5HAS01 AU439145__AU5HIN01 US3EC08M__US5BALAD US3EC08M__US5BALAE US3EC08M__US5BALAF; do
  rmof() { grep -oP "XB snd n=\d+ in_hull=\d+ mean_abs=[\d.]+ rmse=\K[\d.]+" "$RES/$pair.$1.txt" 2>/dev/null | head -1; }
  isof() { grep "XB iso_dev" "$RES/$pair.$1.txt" 2>/dev/null | grep -oP "truth_to_recon n=\d+ mean=\K[\d.]+" | head -1; }
  printf "%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" "$pair" \
    "$(rmof naive)" "$(rmof relax)" "$(rmof shallow)" "$(rmof shallow_depare)" \
    "$(rmof shfield)" "$(rmof relax_--strip-field)" "$(isof naive)" "$(isof relax)"
done

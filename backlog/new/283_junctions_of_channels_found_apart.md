# 283 — Which channel goes on where three channels found apart meet

- Stage: 4
- Module: GEOMORPH
- Complexity: medium
- Filed: 2026-12-26 (review of #281)
- Relates: #118, #255, #281

#281 chooses the main line at a fork inside one channel. Where channels found apart meet, `linkOnward` links exactly two; of three "nothing says which arm goes on", and `ChannelNet` joins the ends by distance. So `joins` in `<out>.iso.thalwegs` can call the deeper channel the branch. The lines on the map are the same, the order in the file is wrong.

Nine such places on six charts, class J in [the ledger of #281](../claude/281/LEDGER.md): AU439145 (25696, 64315), GR5QQK01 (9312, 5082), JP34NC8G (86781, 26114), JP54NC8J (2189, 18160), NO3B1208 (36537, 88089), (32275, 6548), (68226, 61918), (46727, 35030), (49654, 65698).

Also seen in #281, from the way a line from a head picks its channel (#118): on GR3CFQQK line 49 ends on the nearer line 12 since that one moved, and passes a slope from 29.0 to 20.1 m at (69048, 96855). Before, it ran on to the main line without one.

**Done when** the rule of #281 (deeper pass, open end, longer way) also orders channels found apart, the nine places are gone or explained, and the line on GR3CFQQK does not climb.

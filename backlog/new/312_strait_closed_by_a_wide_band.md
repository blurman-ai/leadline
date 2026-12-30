# 312 — A strait closed by one wide depth band, on a Japanese chart

- Stage: showcase; status: new.
- Module: film (#259), navigation film, chapter 2; route appraisal.
- Depends on: none.
- Complexity: medium.
- Filed: 2026-12-30 by the author's request.

## Why

A depth area is encoded as one range. Where the range is very wide, 20 to 200 m for example, a check that trusts its
shallow end closes the whole area, although the soundings inside it read 50 to 70 m. The author has seen this on
Japanese charts: whole straits between islands become impassable for that reason alone (author, 2026-12-30). A
practitioner describes the same portrayal on ENCs:
[Capt. Raghu Sharma, 2026](https://forum.gcaptain.com/t/ecdis-depth-portrayal-how-often-do-we-check-the-underlying-enc-attributes/79014).
More in [the pain and who has it](../../docs/MARKET_PAIN_AND_USERS.md#in-the-words-of-practitioners).

The author calls it a very large problem. The navigation film gives it a chapter, and the chapter needs a real place.

## Question

On which Japanese ENC does one wide depth band close a strait between islands, and what does the program give there?

## Done when

- [ ] A list of candidate places from Japanese ENCs (the corpus and `data/` hold `JP*` cells; more may be converted
      with `tools/enc_to_chart.py`): chart, position, the encoded range of the area, the soundings inside it, the width
      of the strait. Found by a search over the charts, not by eye alone.
- [ ] For the best one or two: `leadline route` through the strait for a stated draught and margin in the three modes
      (raw band, naive, surface). The band must refuse and the surface must give a way; if it does not, say so.
- [ ] The confidence along that way, and the status (Go or Caution). Soundings inside the band should make it better
      supported than the Cooper River bend; report the number, whatever it is.
- [ ] A check that the place is one ships use, from a public source, or the plain statement that it was not checked.
- [ ] Two stills on one camera, band and surface, in `gates/312_wide_band_strait/`, and the numbers for the
      [screenplay](../../gates/259_film/NAVIGATION_SCREENPLAY.md), whose chapter 2 holds placeholders until then.
- [ ] Whether the seabed rules of chapter 3 can be shown on the same chart, so that the film needs no fourth place.

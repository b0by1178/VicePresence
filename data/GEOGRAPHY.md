# VicePresence 0.10.3 — geographic renovation checkpoint (source only)

## Changes from the audited geometry
- The original 1,072 anchors, radii, safe disks, 52×56 grid and 5,308 nearest candidates remain unchanged (canonical geometry digest preserved). The 100 label names and all source parent/repair definitions are retained.
- The generator computes a conservative relaxed nearest region offline per eligible land anchor. Its supplemental list contains possible same-county named land anchors whose estimated radius can cover a query outside the nearest anchor's estimated radius. The region is expanded using a 256 squared-unit halfplane margin and 2-unit circle/square margin for float rounding. These are not map polygons or in-game region boundaries. Candidate circles are not enlarged at runtime. Origin water rows and unknown counties cannot promote a land label. A recovery uses the alternative's inherited base label, not a widened local name repair.
- 1,064 candidate IDs for 198 origins (15 max per origin); 1,073 offsets. Both arrays are uint16 (4,274 bytes). Water flag uses the existing 20-byte Anchor padding; diagnostic selection reason uses the existing 8-byte GeoMatch padding. Normal nearest search unchanged. No additional native, sampling deadline, global scan, allocations or runtime index generation.
- Exact named/water centres and original correction disks are protected. The cached nearest-anchor identity remains the actual nearest even on recovered labels. Stabilization now applies only to ordinary labels of the same city and county, not water, broad fallbacks or corrections.
- City/locality, full hierarchy and the new City + area format all use the reviewed static label table. No duplicate city/area when identical. The default area format and existing numeric preference IDs remain untouched. In locality-only format, equivalent district labels collapse before Discord activity comparison.

## Name and hierarchy review
- Source: the bundled unchanged ViceMenu TSV, same MIT attribution and pinned revision documented below. All 1,086 source records, all 100 display labels, named ancestry and four formats were checked. The generated audit/label_review.csv lists every label and its parent-based formats.
- Keep Gellhorn distinct from Port Gellhorn; the existing radius-bounded repair remains unchanged. Gellhorn Raceway retains the Gellhorn locality, Mount Kalaga retains Kalaga; no unsupported re-parenting.
- `port vc` remains normalized to Port Vice City. VCIA remains exactly as in the source because no full verified spelling is supplied. Vice Beach remains its own named locality in the source, not silently grouped into Vice City. Belpoint, Sandbars and Capri Island retain Leonida when their county is unconfirmed; no invented county assignment.
- Preserve 66 water centres and broad county fallback for water-nearest queries, even if a land circle overlaps. Water flag describes the catalogue anchor, not the player's actual water state. No new map assets, source data, new names or coordinate estimates. Future name expansions and geographic boundary data require reliable evidence.

## Offline findings
- Reproducibility and independent exhaustive comparisons passed. On the 14,136-point synthetic planning grid, 78 previously broad labels recovered a same-county land name; 1,560 extra supplemental distance checks in total (about 0.11 per sampled query, not an FPS metric).
- 25,728 additional radius-edge samples plus the previous 10,880 nearest-index, 9,125 local-repair/boundary and 8,576 certified-cache samples passed.
- The new format and optional diagnostic-reason integration have static checks; all C++ tests and game validation remain pending. See audit/GEOGRAPHY_RENOVATION.md.

---

# VicePresence 0.10.1 — geographic data and local repairs

## Source and provenance
- Unchanged 1,086-row filtered ViceMenu catalogue (Ethan Aldrich, MIT), derived from [menu/placelist.h at revision 16b4d6ed3a3a5d9288b821b2b286ddbd173798ae](https://github.com/0x000NULL/vicehook/blob/16b4d6ed3a3a5d9288b821b2b286ddbd173798ae). Raw upstream SHA-256: 88a2a9e9a1e32c443abee0931479669878502d888c913655e04e5066f21cd843 (317,759 bytes). Only categories 0–6 selected, map build 1.0.2.1; 1 state, 5 counties, 2 districts, 50 city/town rows, 172 neighbourhood rows, 790 subareas and 66 water rows. MIT notice: ../third_party/VICEMENU-LICENSE.txt.
- The 0.9.1 VicePresence landmarks, coordinates and circle radii are prior estimates authored for this project, not official polygon limits. The original source data is unchanged; the separate location_repairs.json documents a conservative display correction layer. No third-party map or competing presence mod asset/code/catalogue was imported.
- Public name corroboration: [Rockstar Games — GTA VI page](https://www.rockstargames.com/VI/only-in-leonida/kalaga) confirms Mount Kalaga as a named region; [Rockstar media](https://www.rockstargames.com/VI/media/screenshots) explicitly uses Mount Kalaga National Park and Port Gellhorn. [Hub of GTA map guide — Raceway](https://hubofgta.com/gta-6/map?place=gellhorn-raceway) and [Peacock Estates](https://hubofgta.com/gta-6/map?place=peacock-estates) distinguish the names; [GTA VI Explorer — Flamingo Island](https://six.mics.dev/places/area/flamingo-island) corroborates previous label; [map street/place list](https://hubofgta.com/gta-6/map?place=capri) corroborates Port Vice City spelling. These public name references do not establish exact world coordinates or boundaries; all local correction coordinates and radii remain the existing 0.9.1 estimates. No external coordinates or artwork imported.

## Resolved hierarchy
- 93 source names retained (port vc normalized to Port Vice City); 3 missing-parent labels and 4 local labels add up to 100 display names. Belpoint (7), Sandbars (13), Capri Island (1) are literally referenced as parents in the source; create label-only nodes with no artificial coordinates. No verified county for these three in this source; hierarchy falls back to Leonida rather than guessing. 35 rootless rows named Leonida, ... now explicitly inherit Leonida; unchanged display result.
- Gellhorn and Port Gellhorn retain separate named centres. For 34 eligible unnamed land anchors, a single preselected correction may replace the base label when the current coordinate is inside both the existing anchor coverage and the relevant old 0.9.1 circle:
  - Gellhorn -> Port Gellhorn, only in the former Port Gellhorn circle.
  - Gellhorn -> Gellhorn Raceway; city-only format stays Gellhorn (source locality).
  - Kalaga -> Mount Kalaga; city-only format stays Kalaga.
  - Peacock Bay -> Peacock Estates; Vice City parent.
  - Washington Beach -> Flamingo Island; Vice Beach parent.
- This restores local display details without replacing named source centres, without global aliases and without asserting exact real boundaries. Other labels in the old circles remain intact, and unknown/out-of-coverage points remain broad or omitted. VCIA remains the upstream map label. The user's original report did not include exact coordinates: these are bounded source-based compatibility fixes, not confirmation of the exact location in the game.

## Reproduce offline
From project root: python3 tools/import_locations.py --check checks src/location_index.hpp against the original TSV and location_repairs.json. Run without --check to regenerate. --upstream accepts only the pinned source matching its SHA. python3 tests/check_locations.py --report audits all rows and names and generates CSVs. No compile required.
- 1,072 unique centres, 52×56 cells of 512 units, 5,308 entries, 1.82 mean candidates, maximum 18. Exact geometry (including safe radii) verified against 0.10.0 digest.
- Offline pruning uses the distance bound and affine dominance against competing anchors to exclude impossible repair candidates. A single ID occupies existing padding; C++ asserts that the anchor size is still 20 bytes. Check the local radius only for flagged anchors. No allocations, additional native queries, I/O, extra global lookup or candidate scan.
- The verified nearest-centre cache remains; the selected anchor's corrected label is recalculated when coordinates change. 0.10.5 separates the raw certified nearest-centre cache from presentation. One ambiguous sample may retain an ordinary covered label in the same locality or the broad county when moving from a water anchor onto land; a second sample confirms the new result. A land label never persists over a water anchor, exact centre, local repair or unknown/uncovered result.
- No polygon data, real water-state detection, or newly sourced map assets. The model still uses approximate radii (250–1,000 units and max coverage 1,800), so boundaries and real-game display require validation. See ../audit/PRECISION_REVIEW.md and the regenerated CSV reports for this source-only revision. No live-game validation of 0.10.5.

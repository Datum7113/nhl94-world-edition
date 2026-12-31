# Unverified players

Project policy: a player is **not** omitted just because handedness could
not be verified automatically. The league JSON keeps the player with
Left (`L`) as the fallback for both skaters (shoots `L`) and goalies
(catches `L`), and this checklist is the manual verification list.

Jersey numbers and stats are still never invented. A player without a
verified 2025-26 jersey stays out of the JSON until a number is supplied.

Re-running `tools/import_nhl_2025_26.py`, `tools/import_shl_2025_26.py`,
`tools/import_nl_2025_26.py`, `tools/import_liiga_2025_26.py`,
`tools/import_del_2025_26.py`, `tools/import_extraliga_2025_26.py`, or
`tools/import_khl_2025_26.py` prints the current handedness fallbacks.
Update this file after a refresh.

## NHL 2025-2026

The NHL checklist is clear. The maintainer verified the four remaining items:

- Jake Livanavage (PIT #57) shoots `L`. Position is now `LD`.
- Anton Wahlberg (ANA) jersey `#24`. Added to `nhl_2025_26.json`.
- Maksymilian Szuber (MTL) jersey `#79`. Added as `LD`.
- David Gustafsson (PIT) jersey `#13`. Added to `nhl_2025_26.json`.

No NHL player currently uses the Left-handed fallback.

## SHL 2025-2026

The SHL checklist is clear. The maintainer verified all 12 previously fallback
players:

- Joey LaLeggia (DIF #21) shoots `L`
- Hugo Severgårdh (DIF #39) catches `L`
- August Tornberg (FBK #52) shoots `R`
- Lukas Höglind (HV7 #60) catches `L`
- Ty Rattie (LHC #39) shoots `R`
- Axel Göransson (MIF #35) catches `L`
- Maximilian Eisenmenger (MIF #16) shoots `L`
- Sean Malone (ORE #19) shoots `L`
- Martin Lundberg (SKE #27) shoots `L`
- Carl Lidö (TIK #1) catches `L`
- Max Berglund (TIK #1) catches `L`
- Elias Lindgren (VLH #23) shoots `L`. Position is now `LD`.

No SHL player currently uses the Left-handed fallback.

## NL 2025-2026

The National League checklist is clear. The maintainer verified all 25 items.

The 17 previously fallback players all shoot or catch `L`:

- Hugo Cerviño (AJO #28) catches `L`
- Fabio Haller (AJO #28) catches `L`
- Nassim Jaafri-Hayani (AMB #31) catches `L`
- Aris Häfliger (AMB #96) shoots `L`
- Olmo Albis (AMB #50) shoots `L`
- Louis Wehrli (BIE #1) catches `L`
- Lucas Rötheli (BIE #1) catches `L`
- Santo Simmchen (EVZ #2) catches `L`
- Alessio Guignard (FRI #26) shoots `L`
- Ludovic Hauser (FRI #48) catches `L`
- Aaron Till Theler (FRI #48) catches `L`
- Alain Bircher (FRI #92) shoots `L`
- Edoardo Berti (GSC #1) catches `L`
- Guus Van der Kaaij (HCD #26) shoots `L`
- Cedric Gerber (KLO #50) catches `L`
- Sacha Berthoud (LAU #99) shoots `L`
- Ianfranco Vargas Sanchez (SCR #1) catches `L`

Added with the maintainer's jersey and position calls:

- Nils Saladin (SCR #13) `LW`. SCR had the fewest left wings.
- Levin Moser (SCB #17) `C`
- Villiam Haag (ZSC #99) `RW`
- Jarno Kärki (ZSC #99) `C`
- Gian Keller (KLO #57) `LD`. He shoots `L`, and Kloten had fewer left
  defencemen than right defencemen.
- Aris Conceprio (AMB #79) `C`
- Manuele Tallarico (AMB #92) `RW`. Ambri had the fewest right wings.
- Dominik Binias (FRI #25) `RW`. Fribourg had the fewest right wings.

No National League player currently uses the Left-handed fallback.

## Liiga 2025-2026

The Liiga checklist is clear. The maintainer verified all 13 items.

- Matias Mäntykivi (ILV #12) shoots `L`
- Aaron Hakala (JUK #9) shoots `R`
- Sisu Heikkeri (JUK #36) catches `L`
- Eetu Liukkonen (JUK #35) catches `L`
- Aapo Katavisto (KES #22) shoots `R`
- Jimi Suomi (KOO #42) shoots `L`. Position stays `RD` from the official
  right-defence role.
- Ludvig Larsson (SPO #61) shoots `L`

Added with the maintainer's 2025-26 jerseys:

- Olli Eloranta (HPK #16) `LW`
- Topias Paganus (TPS #25) `LD`
- Topi Tikkanen (ASS #5) `LD`
- Miska Helenius (ASS #9) `LW`
- Luukas Koski (ASS #20) `LW`
- Leevi Leppälahti (ASS #34) `G`

No Liiga player currently uses the Left-handed fallback.

## DEL 2025-2026

The DEL checklist is clear. The maintainer verified or accepted all 52 items.

The five previously fallback players all shoot or catch `L`:

- Mathis Löwe (BHV #35) catches `L`. The official bio left the catching
  hand unknown; the maintainer confirmed the Left fallback.
- Dominik Klein (KEC #73) shoots `L`
- Max Ziergiebel (KEC #68) shoots `L`
- Thor Scheida (KEC #58) catches `L`
- Gianluca Bäuml (SWW #29) catches `L`

The maintainer approved the 47 stored forward slots as-is, including Enrico
Henriquez Morales (AEV #52) `C`, Danjo Leonhardt (STR #53) `C`, and
Boaz Bassen (SWW #64) `C`.

No DEL player currently uses the Left-handed fallback.

## Czech Extraliga 2025-2026

The Czech Extraliga checklist is clear. The hokej.cz 2025-26 soupiska
listed a shooting or catching hand for every imported player, and every
player has a verified 2025-26 jersey from the season roster or an official
game sheet.

No Czech Extraliga player currently uses the Left-handed fallback.

## KHL 2025-2026

The KHL checklist is clear. The official en.khl.ru 2025-26 player profiles
listed a shooting or catching hand for every imported player, and every
player has a verified 2025-26 jersey from the season club stats.

Adam Scheel (BAR #41) catches `L`. HC Barys's 18 September 2025 signing
announcement lists Catch: Left. The official KHL profile lists хват
правый, so the club catching hand is stored.

No KHL player currently uses the Left-handed fallback.

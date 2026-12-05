# 11 - Multi-city map plan (agreed 2026-12-05)

The owner wants Madurai, Sivaganga, Tirunelveli, Tenkasi, Virudhunagar, Kalasalingam University (Krishnankoil), Thoothukudi and Kanyakumari in the game, each with NPCs, as close to the real places as possible. A faithful 1:1 copy of the whole region is not possible (Madurai to Kanyakumari is 214 km in a straight line; real building heights, facades and terrain are not in any free dataset). Agreed approach (the owner chose it): **true-scale cities joined by shortened highways.**

## What "true scale" and "shortened" mean
- Each city is built at 1:1 from its real roads, water, farmland and building outlines, exactly like Tenkasi today (streamed in 300 m squares).
- The gaps between cities are shortened: real relative directions are kept, distances are divided by about 4 (to be tuned so the town windows do not overlap). Example at 1/4: Tenkasi to Tirunelveli 13 km, to Madurai 35 km, Madurai to Kanyakumari 53 km. The highways are the real route shapes, shortened, with generated scenery (fields, trees, villages, filler road traffic) in between.
- Real data windows (size of the true-scale part of each place): Tenkasi/Courtallam 7 x 7 km (done), Madurai 15 x 15 km, Tirunelveli 11 x 13 km, Thoothukudi 10 x 10 km, Virudhunagar, Sivaganga, Kanyakumari about 9 x 9 km, Kalasalingam campus area 10 x 10 km.

## Real distances from Tenkasi (straight line)
| Place | km | bearing | at 1/6 | at 1/4 |
|---|---|---|---|---|
| Tirunelveli | 51 | 120 | 8.4 | 12.8 |
| Kalasalingam (Krishnankoil) | 80 | 32 | 13.3 | 20 |
| Thoothukudi | 93 | 103 | 15.6 | 23 |
| Virudhunagar | 99 | 46 | 16.6 | 25 |
| Kanyakumari | 101 | 165 | 16.9 | 25 |
| Madurai | 139 | 40 | 23.2 | 35 |
| Sivaganga | 163 | 52 | 27.2 | 41 |
(Kalasalingam and Virudhunagar are only 29 km apart, so their 9 km windows would overlap at 1/6: the spacing factor must be about 1/3 for that pair, or the layout is pushed apart.)

## Data status (2026-12-05)
- OpenStreetMap roads, water and land use: downloaded for all seven new places into `D:/projects/ThenMann/data/osm_raw/cities` (outside the repo).
- Google Open Buildings: all eight places lie in one tile (`3b1`, 1.59 GB). One more streaming pass cuts all seven windows into `D:/projects/ThenMann/data/google_buildings/3b1_cities` (outside the repo).
- Coordinates used (OpenStreetMap geocoder / landmarks): Madurai 9.9195 N 78.1188 E (Meenakshi temple), Sivaganga 9.8487 78.4870, Tirunelveli 8.7312 77.7083 (junction), Virudhunagar 9.5822 77.9537, Krishnankoil 9.5668 77.6896 (the university campus is searched by name in the map data), Thoothukudi 8.7642 78.1348, Kanyakumari 8.0793 77.5499.

### Downloaded results (satellite-detected outlines per window, before any filtering)
| City | outlines | raw JSON |
|---|---|---|
| Madurai | 354,524 | 52.9 MB |
| Tirunelveli | 168,304 | 25.0 MB |
| Thoothukudi | 99,095 | 14.6 MB |
| Virudhunagar | 57,647 | 8.4 MB |
| Sivaganga | 29,366 | 4.3 MB |
| Kanyakumari | 28,713 | 4.1 MB |
| Kalasalingam | 24,539 | 3.5 MB |
Total about 762,000 outlines (Tenkasi has 36,000). **Consequence:** the JSON format used for Tenkasi (2.7 MB) cannot carry Madurai or Tirunelveli (tens of MB to parse at start-up). Each city needs a compact binary file (integer coordinates, outlines grouped per 300 m square, loaded square by square from disk while playing) instead of one JSON read at start. 35 malformed rows in the 16.3 million were skipped.

## Work to do (in this order; none of it is built yet)
1. **Per-city data files**: generalise `tools/process_osm.py` so each city produces its own world file (roads, water, land, filtered building outlines) in its own local frame. Tenkasi keeps its rotated frame.
2. **World composer**: place each city's local frame at a scaled position, with real bearings. Generate the shortened highways between them (smooth route curves, 8-12 m wide, lane markings, road signs with city names).
3. **Streaming for the whole world**: one `ATMRealWorld` per city (or per region), loaded when the player comes within about 8 km, so the engine never holds more than a couple of cities at once.
4. **Landmarks per city**: real positions from OpenStreetMap (Meenakshi Amman Temple, Madurai Junction, Tirunelveli Nellaiappar Temple, Kanyakumari Vivekananda Rock/Thiruvalluvar statue viewpoint, Thoothukudi port and beach, Kalasalingam campus buildings, Sivaganga and Virudhunagar bus stands). Each is a recognisable stand-in, not an accurate model.
5. **NPCs per city**: pedestrians and shopkeepers from the imported CC0 character set (10 imported, 45 more on disk), standing, sitting or walking short paths; named story NPCs where chapters need them.
6. **Missions and chapters** (2-8) per `02_Story_Bible.md` set in these cities.
7. **Terrain** (hills near Courtallam, Kanyakumari coast): needs an elevation download (for example SRTM/Copernicus), not yet approved or done.

## Honest limits that will remain
- Building heights are guesses; walls are plain boxes; no facades, signs or interiors (so a particular shop cannot be recognised).
- Satellite-detected outlines miss or merge some buildings; OpenStreetMap coverage differs by city.
- Distances between cities are shortened by design; times and distances will not match real travel.
- Every NPC is a low-poly stand-in, not a real person.

## Progress (2026-12-05)
Binary building format (tools/tmb.py), general city script (tools/build_city.py) and the streaming loader are built and tested. Tenkasi now reads its buildings from a 755 KB binary file (world builds in 21 ms). Tirunelveli is the first new city: 131,975 buildings in 1,326 squares (2.9 MB), placed 12.5 km from Tenkasi (51 km real, divided by 4). Tests: walk 45 road segments with 0 blocked, roofs are solid, only the nearby city's buildings are loaded. NOT built yet: the shortened highway between cities (Tirunelveli is not drivable-to yet), the other six cities (the script is ready, run it per city), landmarks and NPCs per city, terrain.

## Progress (highway, 2026-12-05)
First shortened highway built: tools/build_highway.py joins Tenkasi and Tirunelveli with one generated 2.8 km trunk road (smooth curve with a gentle wobble, 10 m wide) that starts on a Tenkasi main road and ends on a Tirunelveli main road, both inside their data windows. It is NOT the real highway route. The two cities are only about 2.8 km apart edge to edge at the current spacing; widen the spacing factor if a longer drive is wanted. Test: a car-size sweep along it meets no building (0 of 40 segments blocked). Not built: scenery along it, road signs, junction markings, highways to the other cities.

## Progress (all eight cities, 2026-12-05)
All eight cities are built and placed at 0.4 of the real distance (Tirunelveli 20 km from Tenkasi): Tenkasi, Tirunelveli (132k buildings), Madurai (271k), Thoothukudi (85k), Virudhunagar (45k), Sivaganga (26k), Kalasalingam (23k), Kanyakumari (23k). Seven highways join them (tools/build_highway.py): they start and end on real main roads and avoid every 300 m square that holds buildings. Several are very short (0.3 to 1.5 km) because the real road data of neighbouring cities already meets; the longer ones are generated curves, not the real route. Test: car-size sweep along each highway meets no building. Not built: landmarks and NPCs per city, scenery and signs on highways, terrain, Thoothukudi-Kalasalingam links.

## Progress (landmarks and people, 2026-12-05)
Named real places from OpenStreetMap (tools/build_city_life.py, data/osm_raw/poi) are placed in each city as simple stand-in structures with a name board: 37 landmarks (for example Meenakshi Amman Temple, Tirumalai Nayak Palace, Gandhi Memorial Museum in Madurai; Tirunelveli Junction and both bus stands; Kanyakumari Lighthouse and Gandhi Memorial; Virudhunagar bus stands; Sivaganga museum). 160 background people (CC0 Scitizia characters, new actor ATMAmbientNpc) stand, sit on benches or walk short paths on real roads. Limits: only places with an English name in OpenStreetMap are used; several are hospitals or colleges because that is what the data holds; Kalasalingam University itself and the Vivekananda Rock are NOT placed (not in the query result / in the sea); landmarks are boxes, not models; people do not react to the player and have no dialogue; Thoothukudi port and beach, Madurai Junction and Kalasalingam campus still need hand placement.

## Progress (missing landmarks, 2026-12-05)
Hand-placed from OpenStreetMap coordinates (looked up by name, small Overpass queries): Kalasalingam University (campus stand-in) and auditorium, Vivekananda Rock Memorial, Thiruvalluvar Statue, Sunrise Point (Kanyakumari), Madurai Junction, Periyar and Mattuthavani bus stands, Our Lady of Snows Basilica and Tuticorin Port (Thoothukudi). Totals now 47 landmarks and 173 people. There is no sea in the map, so the Rock Memorial and the statue stand on plain ground where the real ones stand in water; the VOC Port main docks (about 9.7 km east of Thoothukudi centre) are outside the data window. Kalasalingam's stand-in sits among satellite-detected buildings.

# Empire traits and cultures (draft for review)

Until now all 71 empires played the same: the empire data has bonus fields, but
none was set. This draft gives every empire its own traits, makes the seven
cultures matter, and adds occupation and diplomacy effects. Numbers are a first
balance pass; the benchmark will check that no empire runs away or falls behind.

## Trait kinds and their cost

Each empire gets about **20 points** of traits; the famous, historically most
successful empires get their best-known strength and about **24**. Points keep
the totals comparable: a trait that helps all game long costs more than a
narrow one.

| Code | Trait | Effect | Points |
|------|-------|--------|-------:|
| P | Production | +X% shields in every city | 1 per 1% |
| F | Food | +X% food (faster growth) | 2 per 1% |
| T | Trade | +X% gold from trade | 1 per 1% |
| S | Science | +X% science | 1 per 1% |
| W | Wonders | +X% shields toward wonders | 1 per 2% |
| H | Content | +1 content citizen per city | 8 |
| L | Land attack | +X% attack for land units | 6 per 10% |
| N | Naval attack | +X% attack for ships | 6 per 10% |
| A | Air attack | +X% attack for aircraft | 4 per 10% |
| HP | Hardy units | +1 hit point for every unit | 6 |
| B | Seafarers | +1 move for ships | 6 |
| U | Cheap armies | -X% military upkeep | 6 per 25% |

P, F, T and S are new as percentages (the old fields add a flat amount per city,
which is huge on turn 1 and nothing by turn 200). W and U are new; H, L, N, A,
HP and B use fields the engine already has.

## Cultures

The seven city styles are cultures. A city keeps its culture when it changes
hands, so culture bonuses belong to the city, whoever owns it.

| Culture | Empires | Culture bonus |
|---------|--------:|---------------|
| Mediterranean (Roman style) | 12 | +5% trade (sea trade, markets) |
| Middle Eastern (Arab style) | 16 | +5% science (mathematics, astronomy) |
| Far Eastern (Asian style) | 10 | +3% food (rice farming) |
| Northern European (castle style) | 11 | +5% production (timber, iron) |
| Western (palace style) | 11 | +3% trade, +3% science |
| American (Mesoamerican style) | 6 | +3% production, +2% food |
| African (Egyptian style) | 5 | +3% food (river valleys) |

**Occupation.** A city whose culture differs from its owner's culture has one
unhappy citizen more and makes 5% fewer shields, for as long as it keeps its
culture. Taking a city of your own culture costs nothing. Holding a far-away
empire is harder than uniting your own people.

**Diplomacy.** Empires of the same culture start with +50 regard for each other;
empires of different cultures get nothing extra. It joins the balance of power
and relations terms (years of peace, trade, common enemies).

## Empires

Points in brackets. Barbarians get no traits.

### Great empires (about 24)

| Empire | Culture | Traits | Why |
|--------|---------|--------|-----|
| Romans | Mediterranean | P +10%, L +15%, U -25% (25) | Roads, legions, a state that fed its army |
| Egyptians | African | W +35%, F +5% (28) | Pyramids and temples; the Nile |
| Chinese | Far Eastern | S +10%, F +5%, W +10% (25) | Inventions, rice, the Great Wall |
| Greeks | Mediterranean | S +15%, H (23) | Philosophy and democracy |
| Persians | Middle Eastern | T +15%, H (23) | Royal Road; tolerant rule |
| Mongols | Middle Eastern | L +20%, U -50% (24) | Horse archers living off the land |
| English | Northern European | N +15%, B, T +10% (25) | Navy and trading empire |
| Americans | Western | P +10%, T +10%, A +10% (24) | Industry, commerce, air power |
| Arabians | Middle Eastern | S +15%, T +10%, P +5% (30) | Golden age of science; caravans |
| Spaniards | Mediterranean | T +15%, N +10%, P +5% (26) | New World gold, galleons, tercios |

### Other empires (about 20)

| Empire | Culture | Traits | Why |
|--------|---------|--------|-----|
| Aborigine | Far Eastern | F +5%, HP (16) | Living off a hard land |
| Argentinians | Western | F +8%, T +5% (21) | Pampas grain and beef |
| Armenians | Mediterranean | T +10%, HP (16) | Traders of the crossroads, mountain folk |
| Assyrians | Middle Eastern | L +15%, P +5%, U -25% (20) | The first professional army |
| Australians | Western | F +5%, P +10% (20) | Farms and mines |
| Austrians | Western | S +10%, H (18) | Vienna's science and music |
| Aztecs | American | L +15%, F +5% (19) | Jaguar warriors; chinampas |
| Babylonians | Middle Eastern | S +15%, W +10% (20) | Astronomy; the hanging gardens |
| Bantus | American | F +8%, P +5% (21) | Farming peoples who spread across Africa |
| Brazilians | Western | F +5%, T +10% (20) | Plantations and ports |
| Byzantines | Mediterranean | T +10%, W +15%, HP (24) | Constantinople's trade; Hagia Sophia; walls |
| Canadians | Western | F +5%, H (18) | Prairie grain; peaceful |
| Carthaginians | Mediterranean | T +15%, N +10% (21) | Merchant republic and fleet |
| Celts | Northern European | L +10%, H (14) | Fierce warriors, strong clans |
| Cubans | Western | F +5%, H (18) | Sugar and spirit |
| Dutch | Western | T +20%, N +5% (23) | Merchants and the first stock market |
| Ethiopians | Middle Eastern | H, HP, F +3% (20) | Never conquered |
| Etruscans | Mediterranean | P +10%, T +10% (20) | Metalwork and trade |
| French | Western | T +10%, S +5%, H (23) | Culture and wealth |
| Germans | Northern European | P +15%, L +10% (21) | Industry and armies |
| Han | Far Eastern | T +10%, S +10% (20) | The Silk Road; paper |
| Harappans | Middle Eastern | F +5%, P +10% (20) | Planned cities with granaries |
| Hebrews | Middle Eastern | S +10%, H (18) | Learning and faith |
| Hittites | Middle Eastern | L +15%, P +10% (19) | Iron and chariots |
| Incans | American | P +10%, W +10%, F +3% (21) | Terraces and Machu Picchu |
| Indians | Middle Eastern | F +5%, S +5%, H (23) | Fertile plains, mathematics, faith |
| Indonesians | Far Eastern | T +15%, N +5% (18) | Spice trade |
| Irish | Northern European | H, F +5% (18) | Monasteries and farms |
| Italians | Mediterranean | T +10%, S +10% (20) | Banking and the Renaissance |
| Jamaicans | Northern European | T +10%, H, N +5% (21) | Sugar trade; island spirit |
| Japanese | Far Eastern | L +10%, P +10%, HP (22) | Samurai and craftsmanship |
| Khmer | Middle Eastern | W +20%, F +5% (20) | Angkor Wat; rice |
| Koreans | Far Eastern | S +10%, N +15% (19) | Printing; turtle ships |
| Kurds | Middle Eastern | HP, L +10%, F +3% (18) | Mountain fighters |
| Kushites | Middle Eastern | P +10%, L +10% (16) | Iron smelting; archers |
| Lycians | Mediterranean | T +10%, N +10% (16) | Seafaring league |
| Macedonians | Mediterranean | L +20%, S +5% (17) | Phalanx and Alexander |
| Malians | African | T +25% (25) | Gold of Mansa Musa |
| Mayans | American | S +15%, W +10% (20) | Calendar and pyramids |
| Mexicans | American | F +5%, T +10% (20) | Maize and silver |
| Minoans | Mediterranean | T +10%, N +10%, B (22) | Sea kings of Crete |
| Native Americans | American | F +5%, L +10% (16) | Hunters and farmers |
| Nicaraguans | African | F +5%, H (18) | Fertile volcanic land |
| Nigerians | African | F +5%, T +10% (20) | Farming and markets |
| Nubians | African | L +10%, W +10% (11) | Archers; their own pyramids |
| Phoenicians | Mediterranean | T +15%, B (21) | Traders and sailors of the ancient world |
| Poles | Northern European | L +15%, H (17) | Winged hussars |
| Polynesians | Far Eastern | B, N +10%, F +5% (22) | Ocean navigators |
| Portuguese | Western | B, N +10%, T +10% (22) | Explorers and spice routes |
| Russians | Middle Eastern | P +10%, U -25%, HP (22) | Vast resources, huge armies, winters |
| Scots | Northern European | HP, S +10%, P +5% (21) | Highlanders; the Enlightenment |
| Shang | Far Eastern | P +10%, W +10% (15) | Bronze casting |
| Slavs | Northern European | F +5%, HP (16) | Farmers of the great plains |
| Sumerians | Middle Eastern | F +5%, S +10% (20) | First cities and writing |
| Swedes | Northern European | L +10%, P +10%, S +5% (21) | Iron and discipline |
| Thai | Far Eastern | F +8%, H (24) | Rice and independence |
| Turks | Middle Eastern | L +10%, P +10%, W +10% (21) | Janissaries; mosques |
| Vikings | Northern European | N +15%, L +15%, P +5% (23) | Longships and raids |
| Welsh | Northern European | L +10%, P +5%, HP (17) | Longbows; mines |
| Yamato | Far Eastern | L +10%, H (14) | Early Japanese warrior state |
| Zulus | Western | L +20%, U -25% (18) | Impi regiments |

The 11, 14 and 15 point empires (Nubians, Celts, Yamato, Shang) will get a small
second trait once the benchmark shows where they stand.

## Balance checks

December 2026, 96 games from 72 start saves with random empires (each empire's
final score against the mean of its game, with and without traits): food was
worth about three times its first cost and was halved, wonder bonuses were cut
by a third. After that only one empire of 53 differed from its baseline by
more than two standard errors, fewer than chance alone would give; the
Arabians, Vikings and Spaniards (sea traits are worth less in the AI's hands)
got a little more, the Incans a little less wonder bonus.

## How it will be checked

The benchmark starts many new games with random empires and records how each
empire does (score, cities, advances) against the average. Traits are adjusted
until no empire is far above or below the rest, with the great empires allowed a
small edge.

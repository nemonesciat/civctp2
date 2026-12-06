# Empire traits and cultures

Until now all 71 empires played the same: the empire data has bonus fields, but
none was set. This draft gives every empire its own traits, makes the seven
cultures matter, and adds occupation and diplomacy effects. Numbers are a first
balance pass; the benchmark will check that no empire runs away or falls behind.

## Trait kinds and their cost

The great empires of history get about **65 points** of traits, the major
empires about **25**, the minor nations about **12** (see Empires). Points keep
the totals comparable: a trait that helps all game long costs more than a
narrow one. Food costs most: in the benchmark it was worth about three times
production.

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

## The setting (Rules screen)

"Empire traits" on the Rules screen of a new game:

- **Historical** (default): every empire plays with its own traits.
- **Shuffled**: at the start every empire gets the traits of another empire of
  the same tier (great, major, minor), so a game is as strong as usual but who
  has what is a surprise.
- **Wild**: every empire gets the traits of any other empire; a minor nation
  may get a great empire's traits.
- **Off**: no traits, as in the original game.

The setting and the shuffle are saved with the game. Culture (city bonuses,
occupation, kinship) always stays with the empire's own culture. The Players
screen shows the traits of the empire chosen last, or that they are shuffled
or off.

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

Points in brackets. Barbarians get no traits. Three tiers: the great empires of
history get about 65 points and the strongest kinds of trait (food, production,
wonders), the major empires about 25 (food at most +5%), the minor nations
about 12, as flavour (trade, attack, hardy units, content citizens).

### Great empires (about 65)

| Empire | Culture | Traits | Why |
|--------|---------|--------|-----|
| Americans | Western | P +15%, T +15%, F +15%, A +15% (66) | Industry, commerce, farms, air power |
| Arabians | Middle Eastern | S +20%, T +15%, F +15%, P +5% (70) | Golden age of science; caravans |
| Chinese | Far Eastern | F +15%, S +15%, W +20%, P +5% (60) | Rice, inventions, the Great Wall |
| Egyptians | African | W +50%, F +15%, P +5% (60) | Pyramids and temples; the Nile |
| English | Northern European | N +20%, B, T +15%, F +15%, P +5% (68) | Navy and trading empire |
| French | Western | T +15%, S +10%, F +15%, W +10%, H (68) | Culture, wealth, farms, cathedrals |
| Germans | Northern European | P +20%, L +15%, F +15%, S +5% (64) | Industry, armies, science |
| Greeks | Mediterranean | F +15%, S +20%, W +15%, H (66) | Philosophy, democracy, temples |
| Japanese | Far Eastern | P +15%, L +15%, F +15%, HP (60) | Craftsmanship and samurai |
| Mongols | Middle Eastern | L +25%, U -50%, F +15%, P +10% (67) | Horse archers living off the land |
| Persians | Middle Eastern | F +15%, T +20%, P +10%, H (68) | Royal Road; tolerant rule |
| Romans | Mediterranean | F +15%, P +15%, W +10%, L +15%, U -25% (65) | Roads, aqueducts, legions, a state that fed its army |
| Russians | Middle Eastern | F +15%, P +10%, U -25%, HP (52) | Vast lands, huge armies, winters |
| Spaniards | Mediterranean | T +20%, N +15%, F +15%, P +10% (69) | New World gold and galleons |

### Major empires (about 25)

| Empire | Culture | Traits | Why |
|--------|---------|--------|-----|
| Assyrians | Middle Eastern | L +15%, P +10%, U -25% (25) | The first professional army |
| Austrians | Western | S +10%, H, P +5% (23) | Vienna's science and music |
| Aztecs | American | L +15%, F +5%, P +5% (24) | Jaguar warriors; chinampas |
| Babylonians | Middle Eastern | S +15%, W +10%, P +5% (25) | Astronomy; the hanging gardens |
| Byzantines | Mediterranean | T +10%, W +15%, HP, P +5% (28) | Constantinople's trade; Hagia Sophia; walls |
| Carthaginians | Mediterranean | T +15%, N +10%, P +5% (26) | Merchant republic and fleet |
| Dutch | Western | T +20%, N +5%, P +5% (28) | Merchants and the first stock market |
| Ethiopians | Middle Eastern | H, HP, F +3%, P +5% (25) | Never conquered |
| Han | Far Eastern | T +10%, S +10%, P +5% (25) | The Silk Road; paper |
| Hebrews | Middle Eastern | S +10%, H, P +5% (23) | Learning and faith |
| Hittites | Middle Eastern | L +15%, P +15% (24) | Iron and chariots |
| Incans | American | P +15%, W +10%, F +3% (26) | Terraces and Machu Picchu |
| Indians | Middle Eastern | F +5%, S +5%, H, P +5% (28) | Fertile plains, mathematics, faith |
| Italians | Mediterranean | T +10%, S +10%, P +5% (25) | Banking and the Renaissance |
| Khmer | Middle Eastern | W +20%, F +5%, P +5% (25) | Angkor Wat; rice |
| Koreans | Far Eastern | S +10%, N +15%, P +5% (24) | Printing; turtle ships |
| Macedonians | Mediterranean | L +20%, S +5%, P +5% (22) | Phalanx and Alexander |
| Malians | African | T +25%, P +5% (30) | Gold of Mansa Musa |
| Mayans | American | S +15%, W +10%, P +5% (25) | Calendar and pyramids |
| Phoenicians | Mediterranean | T +15%, B, P +5% (26) | Traders and sailors of the ancient world |
| Poles | Northern European | L +15%, H, P +5% (22) | Winged hussars |
| Portuguese | Western | B, N +10%, T +10%, P +5% (27) | Explorers and spice routes |
| Sumerians | Middle Eastern | F +5%, S +10%, P +5% (25) | First cities and writing |
| Swedes | Northern European | L +10%, P +15%, S +5% (26) | Iron and discipline |
| Thai | Far Eastern | F +5%, H, P +5% (23) | Rice and independence |
| Turks | Middle Eastern | L +10%, P +15%, W +10% (26) | Janissaries; mosques |
| Vikings | Northern European | N +15%, L +15%, P +10% (28) | Longships and raids |
| Zulus | Western | L +20%, U -25%, P +5% (23) | Impi regiments |

### Minor nations (about 12)

| Empire | Culture | Traits | Why |
|--------|---------|--------|-----|
| Aborigine | Far Eastern | HP, F +3% (12) | Living off a hard land |
| Argentinians | Western | T +5%, H (13) | Pampas grain and beef |
| Armenians | Mediterranean | T +5%, HP (11) | Traders of the crossroads, mountain folk |
| Australians | Western | P +5%, HP (11) | Farms and mines |
| Bantus | American | P +5%, H (13) | Farming peoples who spread across Africa |
| Brazilians | Western | T +10% (10) | Plantations and ports |
| Canadians | Western | H, T +5% (13) | Prairie grain; peaceful |
| Celts | Northern European | L +10%, H (14) | Fierce warriors, strong clans |
| Cubans | Western | H, T +5% (13) | Sugar and spirit |
| Etruscans | Mediterranean | P +5%, T +5% (10) | Metalwork and trade |
| Harappans | Middle Eastern | P +5%, F +3% (11) | Planned cities with granaries |
| Indonesians | Far Eastern | T +10%, N +5% (13) | Spice trade |
| Irish | Northern European | H, F +3% (14) | Monasteries and farms |
| Jamaicans | Northern European | T +5%, H (13) | Sugar trade; island spirit |
| Kurds | Middle Eastern | HP, L +10% (12) | Mountain fighters |
| Kushites | Middle Eastern | L +10%, P +5% (11) | Iron smelting; archers |
| Lycians | Mediterranean | T +5%, N +10% (11) | Seafaring league |
| Mexicans | American | T +5%, F +3% (11) | Maize and silver |
| Minoans | Mediterranean | T +5%, B (11) | Sea kings of Crete |
| Native Americans | American | L +10%, F +3% (12) | Hunters and farmers |
| Nicaraguans | African | H, T +3% (11) | Fertile volcanic land |
| Nigerians | African | T +5%, F +3% (11) | Farming and markets |
| Nubians | African | L +10%, W +10% (11) | Archers; their own pyramids |
| Polynesians | Far Eastern | B, N +10% (12) | Ocean navigators |
| Scots | Northern European | HP, S +5% (11) | Highlanders; the Enlightenment |
| Shang | Far Eastern | P +5%, W +10% (10) | Bronze casting |
| Slavs | Northern European | HP, F +3% (12) | Farmers of the great plains |
| Welsh | Northern European | L +10%, HP (12) | Longbows; mines |
| Yamato | Far Eastern | L +10%, H (14) | Early Japanese warrior state |

## Balance checks

Tiers (December 2026, 72 games from random-empire starts, score against the
game's mean): great empires 1.05, major 0.84, minor 0.73; a great empire has
the best AI score in 31% of games while great empires hold 18% of the AI
slots (minor nations: 26% of wins, 40% of slots). Without traits the great
empires did worst (0.91): many have warlike AI personalities.

Earlier, with about equal points for every empire:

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

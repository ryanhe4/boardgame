# Dynasty of Eras (working title)

An original 2–4 player online board game. Each player leads a dynasty through successive **Eras**, drafting tiles from a shared **Market** to build up their own territory.

## Language

### Game structure

**Era**:
One of the successive historical periods the game moves through, in a fixed order (Ancient → Classical → Medieval → Renaissance → Industrial). Each Era determines which tiles can appear in the **Market**.
_Avoid_: Age, phase, epoch, round (when meaning an Era)

**Market**:
The shared pool of tiles that every **Player** draws from. Its contents are replaced when a new **Era** begins.
_Avoid_: Shop, supply, display

**Action Die**:
One of the two personal dice a **Player** rolls at the start of each **Round**. Each Action Die pays for one action, and its value limits which tiles that action can involve. Adjusting its value wraps around: 6 + 1 becomes 1, and 1 − 1 becomes 6.
_Avoid_: Dice (unqualified), worker

**Round**:
One of the three rounds of an **Era**. Every **Player** rolls both **Action Dice** at its start, then the Players take turns in the play order the **Play Order Track** sets, each spending one Action Die per **Lap**, for two Laps.
_Avoid_: Turn (when meaning a Round), cycle

**Play Order Track**:
The track of a fixed number of places that sets the play order of each **Round**: Players on a place further ahead go first, and of Players on the same place, the one on top goes first. Players start stacked on the first place in a random order. A Player who advances moves one place ahead, on top of any Player already there, or to the top of the last place if already on it. A **Great Person** can instead keep a Player on top of their place until they leave it. Changes take effect from the next Round.
_Avoid_: Turn order track, initiative track

**Lap**:
One pass through the play order within a **Round**, in which each **Player** takes one turn and spends one **Action Die**.
_Avoid_: Round (when meaning a Lap), pass

**Market Sector**:
One of the six numbered divisions (1–6) of the **Market**. An **Acquire** action may take a tile only from the Sector matching its **Action Die** value.
_Avoid_: Slot, column, depot

**Black Market**:
A small shared display of tiles, separate from the **Market Sectors** and set in the middle of the **Market**, from which a **Player** may **Purchase** a tile whatever their **Action Dice** show. When each **Era** begins, it is dealt anew with a fixed number of tiles drawn at random from that Era's own Black Market tiles, which are kept apart from the tiles the Era brings to the Market; it holds as many whatever the number of Players. It is not refilled during the Era, and what is left is discarded when the Era ends.
_Avoid_: Shop, store, black depot

**Storehouse**:
A shared display of **Wares**, separate from the **Market**, divided into six **Storehouse Sectors**, numbered 1–6 like the **Market Sectors**. Once per **Era**, at the start of its first **Round**, that Round's first **Player** in play order rolls a die and one Ware drawn at random is placed in the Storehouse Sector matching the roll, whatever number the Ware itself carries. It starts the game empty and is never emptied, not even when an **Era** ends, so Wares pile up until a Player takes them.
_Avoid_: Depot, warehouse, goods market

**Storehouse Sector**:
One of the six numbered divisions (1–6) of the **Storehouse**. A **Ship**'s **Build Effect** takes every **Ware** from one Storehouse Sector of the **Player**'s choice. A Ware's own number has nothing to do with the Sector it lies in.
_Avoid_: Slot, column, Market Sector (when meaning the Storehouse's)

**Holding Area**:
A **Player**'s three slots for tiles that have been **Acquired** or **Purchased** but not yet **Built**.
_Avoid_: Storage, hand, reserve

### Actions

**Acquire**:
An action that takes one tile from a **Market Sector** into the **Player**'s holding area. A **Build Effect** can also grant an Acquire limited to a named category or **Trait**: taken without an **Action Die**, from any Market Sector. Like every Acquire it discards a tile from a full Holding Area first, and it is lost in a **Bonus Lap** turn.
_Avoid_: Buy, take, draft (for tiles)

**Purchase**:
Taking one tile from the **Black Market** into the **Player**'s **Holding Area** for a fixed amount of **Gold**, without spending an **Action Die**. It is not an action, so a **Free Action** cannot Purchase. A Player may Purchase once per **Round**, in any one of their turns, a **Bonus Lap** turn included. Like an **Acquire**, it discards a tile from a full Holding Area first.
_Avoid_: Buy, Acquire (for the Black Market)

**Build**:
An action that places a tile from the holding area onto the **Territory**, triggering its **Build Effect**. The tile must go next to an existing tile whose **Tile Value** is within ±1 of the **Action Die** value, counting 6 and 1 as adjacent values. A **Build Effect** can also grant a Build of a tile from the Holding Area without an Action Die: it skips only the Tile Value condition, and the **Player** picks the Tile Value it records. Every Build still needs a hex next to one of the Player's tiles that the tile's **Terrain**, cost and placement rules allow.
_Avoid_: Place, construct, play

**Trade**:
An action that converts goods the **Player** holds into **Gold**, one for one, up to the **Action Die** value in all.
_Avoid_: Ship, market (as a verb), Sell (when meaning Trade)

**Sell**:
An action that spends an **Action Die** to sell every **Ware** of one kind in the **Player**'s **Stockpile** whose number matches the die value, all at once. When two kinds of that number are held, the Player chooses one; the other stays. It earns a fixed amount of **Victory Points** per Ware sold, set by the number of Players, plus 1 **Gold** per Sell. It needs at least one matching Ware, and a real Action Die: a **Bonus Lap** turn may Sell, a **Free Action** may not. A **Build Effect** can also grant a Sell of one kind of Ware whatever its number, without an Action Die, earning the same.
_Avoid_: Trade (when meaning Sell), ship, cash in

**Grow**:
An action that gains a fixed amount of **Population**, whatever the **Action Die** value, plus one more for each **Food** the **Player** spends on it, up to two.
_Avoid_: Recruit, take workers

**Chop**:
An action that clears a Forest hex next to one of the **Player**'s tiles instead of **Building** on it: it gains a fixed amount of **Materials**, places no tile, and turns the hex into Plains. Each Forest hex carries a Chop number, drawn at random at the start of the game and the same on every Player's **Territory**, and the **Action Die** must show exactly that number. A **Bonus Lap** turn may Chop, a **Free Action** may not.
_Avoid_: Clear, harvest, log, Build (when meaning Chop)

**Production**:
The resources a placed **Development** gives its **Player** at the end of every **Era**. Other tiles produce nothing. Separate from the tile's **Build Effect**.
_Avoid_: Income, yield, harvest

**Build Effect**:
What a tile gives its **Player** once, at the moment it is **Built**: resources, a **Free Action** (only a **Settlement**'s), or an **Acquire**, **Build** or **Sell** limited as that action's entry says. The Player may decline a limited action, and one that cannot be taken or runs out of time is lost, as with a Free Action. A tile's base **Victory Points** and **Adjacency Bonus** are separate.
_Avoid_: Build Gain, placement effect, on-build bonus

**Passive**:
A rule change or scoring condition that a placed tile applies to its **Player** from the moment it is placed on their **Territory**, or that a **Great Person** applies while the Player keeps it, such as an Action Die adjustment for one kind of action. A Great Person's Passive is always an exception to a rule, such as **Acquiring** from a **Market Sector** next to the Action Die value; a tile's never is. A Passive that scores does so only at the end of the game. Several tiles of the same type apply their Passive only once.
_Avoid_: Perk, ongoing effect, privilege, knowledge

**Free Action**:
An action of any kind a **Settlement**'s **Build Effect** grants, taken at once without spending an **Action Die**, as if with a die showing any value the **Player** picks. A tile Built this way records that value as its **Tile Value**, and triggers its own Build Effect in turn. The **Player** may decline a Free Action, and one that cannot be taken or runs out of time is lost. The turn goes on while any Free Action is left.
_Avoid_: Bonus action, extra action, free build

**Population**:
Tokens a **Player** spends to adjust an **Action Die** value by ±1, one per step. Besides a **Passive** that adjusts it, this is the only way to adjust an Action Die. A **Grow** gains them.
_Avoid_: Workers, citizens, people

### Tiles

**Tile Value**:
The **Action Die** value recorded on a tile when it is **Built**.
_Avoid_: Tile number, cost, rank

**Settlement**:
A tile that founds a city, with its own **City Ring**. Settlements must be at least three hexes apart. Every Settlement but the **Capital** grants one **Free Action** as its **Build Effect**. A Settlement cannot be Built where its City Ring would hold **Livestock**.
_Avoid_: City, town, castle

**Capital**:
The **Settlement** that every **Player** starts with at the center of their **Territory**. Any **Action Die** value may be used to **Build** next to it.
_Avoid_: Starting castle, home city

**Development**:
A tile that produces resources, such as a farm, mine or **Livestock**. Some types also have a **Passive** tied to development.
_Avoid_: Improvement, field, resource tile

**Livestock**:
A **Development** carrying the Trait of one animal (cattle, sheep or horse), whose base **Victory Points** are its herd size. It may be **Built** only on a hex in no **City Ring**, and produces one **Food**. Its **Adjacency Bonus** is the base Victory Points of the other tiles of the same animal in its **Pasture**.
_Avoid_: Animal tile, herd (when meaning the tile)

**Pasture**:
A group of **Livestock** tiles on one **Territory** joined to each other through neighboring hexes. A tile of any other kind between them splits the group.
_Avoid_: Ranch, farm area, region, Pasture (when meaning a tile)

**Building**:
A tile that grants culture, science or commerce effects, such as a temple, library or market. Besides those, each Building type has either a **Build Effect** or a **Passive**, not both: a Build Effect Building mostly carries **Culture**, a Passive Building mostly **Science**. A **City Ring** may hold at most one Building of each type; a hex in two City Rings counts for both.
_Avoid_: Structure, district

**Wonder**:
A powerful, expensive tile of which only one copy exists in the whole game. It has a strong **Passive**, such as extra **Victory Points** at the end of the game, and, when **Built**, marks one or two empty hexes next to it on which a tile could be placed, picked at random, for an **Upgrade**.
_Avoid_: Monument, landmark

**Ship**:
A tile that may be placed only on River or Coast **Terrain**. Its **Build Effect** takes every **Ware** from one **Storehouse Sector** of the **Player**'s choice into their **Stockpile**, and advances them one place on the **Play Order Track**. It comes from the **Market** like other tiles, and has no **Production**, **Passive**, **Culture** or **Science**.
_Avoid_: Boat, vessel, trade tile

**Great Person**:
A tile a **Player** earns for each **City Completion**, drawn at random from those not yet earned, rather than taken from the **Market**; only one copy of each Great Person exists in the whole game, and once all are earned, City Completions give none. Each Great Person has either a **Passive** or a one-time effect, and either one is an exception to a rule. On earning it, the Player decides once and for all to spend it for a fixed amount of **Gold**, spend it for a fixed amount of **Population**, or else keep it in their **Pantheon** for its Passive if the Pantheon has room, or use its one-time effect at once. A Player who does not decide in time spends it for Gold.
_Avoid_: Hero, specialist, knowledge tile, item, equipment

**Pantheon**:
The place beside a **Player**'s **Leader** for the **Great Persons** they keep, holding at most two. A Great Person never leaves it. It is separate from the **Holding Area**.
_Avoid_: Item slot, inventory, equipment, court

**Upgrade**:
The one-step improvement a tile gets when it is **Built** on a hex a **Wonder** has marked, strengthening that tile's lasting effects and scoring from then on; it never repeats the tile's **Build Effect**. A tile is either upgraded or not. The marks are visible to every **Player**.
_Avoid_: Level up, enhance, promote

**Trait**:
A label on a tile type that rules and effects can ask about. A tile has one category (**Settlement**, **Development**, **Building**, **Ship**, **Wonder** or **Great Person**) and any number of Traits.
_Avoid_: Tag (in prose), keyword, attribute

**Leader**:
A **Player**'s character piece that stands on a hex of their **Territory**: the **Capital** at first, then the hex of their latest **Build**. A Build next to the Leader's hex scores extra **Victory Points**.
_Avoid_: Avatar, pawn, little legend, mascot

**Seat**:
A **Player**'s place at the table, set by the play order at the start of the game and kept for the whole game, even as the **Play Order Track** changes. It decides their **Player Color** and where the others see their **Territory**: every Player sees their own Territory on the near side of the **Market**, and the others' clockwise from it in Seat order.
_Avoid_: Slot, position, player index

**Player Color**:
The color that tells one **Player** apart from the others, drawn from a fixed palette of four by **Seat** and kept for the whole game. Their **Leader** wears it.
_Avoid_: Team color, faction color

**Roll Gathering**:
The scene at the start of each **Round** in which every **Player**'s **Leader** comes out onto the table beside the Market, on its own side, strikes both of its Player's **Action Dice** rolling across the table at the same time as the others, and goes back to its hex. The dice land on the values the Round's roll gave. It is only shown, never part of the rules.
_Avoid_: Dice ceremony, roll event

### Board and scoring

**Territory**:
A **Player**'s personal board: a hex grid of **Terrain** on which they place tiles. Every Player starts from the same Territory map.
_Avoid_: Estate, domain, player board, map (when meaning one Player's board)

**Terrain**:
The land type of a hex in a **Territory** (Plains, Hills, River, Coast, Forest, Mountain). It restricts which tiles may be placed there: only a **Ship** or a Harbor on Coast, and no tile ever on Mountain.
_Avoid_: Biome, land type, ground

**Adjacency Bonus**:
Extra **Victory Points** earned when a tile is **Built** next to specific **Terrain** or tiles. A Build also earns the Adjacency Bonuses of placed neighbors that count the Built tile, since it is their new neighbor.
_Avoid_: Combo, synergy, neighbor bonus

**City Ring**:
The six hexes surrounding a **Settlement**.
_Avoid_: Region, area, district, neighborhood

**City Completion**:
The moment every hex of a **City Ring** holds a tile, for any **Settlement** but the **Capital**. It scores **Victory Points** at once, and scores more the earlier the **Era** in which it happens.
_Avoid_: Region completion, area bonus, filled region

**Era Pioneer**:
A **Player** among the first to achieve a **City Completion** in a given **Era**, who earns extra **Victory Points** for it.
_Avoid_: First-finisher bonus, race bonus

**Victory Points**:
The single score that decides the winner. All scoring, whatever its source, ends up as Victory Points. At the end of the game, leftover Gold converts into Victory Points without being spent. A tie goes to the Player with more **City Completions**, then more **Gold**; Players still tied share the win.
_Avoid_: VP (in prose), score, points (unqualified), fame

**Golden Age**:
The bonus a **Player** earns when both of their **Action Dice** show the same value: they choose, at the start of their first turn in the **Round**, either 2 **Gold** or a turn in the **Bonus Lap**. A Player who does not choose in time gets the Gold.
_Avoid_: Doubles bonus, jackpot

**Bonus Lap**:
An extra **Lap** at the end of a **Round** in which only the **Players** who chose it as their **Golden Age** reward take a turn, in play order. Each rolls one fresh **Action Die** and takes one action with it, but may not **Acquire**, not even with a **Free Action**. They may still **Purchase** if they have not yet done so in the Round.
_Avoid_: Extra round, bonus round, bonus action

### Resources

**Gold**:
The currency spent on a **Purchase**, and on nothing else; it never adjusts an **Action Die** directly. It is counted in end-of-game scoring.
_Avoid_: Money, coins, silverlings

**Food**, **Materials**, **Luxuries**:
The three goods produced by **Developments** and converted by **Trade**. **Materials** pay the cost of a **Wonder** or a tile carrying **Military**; every other tile costs nothing to **Build**. Goods left at the end of the game are worth nothing.
_Avoid_: Goods (when meaning one specific type), commodities

**Wares**:
Tokens, separate from **Food**, **Materials** and **Luxuries**, that come in twelve kinds, each kind carrying a fixed die number (two kinds per number). They enter play only through the **Storehouse**, and a **Player** keeps them in their **Stockpile** until they **Sell** them. Wares left at the end of the game are worth nothing.
_Avoid_: Goods (when meaning Wares), cargo, merchandise

**Stockpile**:
A **Player**'s three slots for **Wares**, each holding any number of Wares of a single kind. When Wares arriving would make more than three kinds, the Player picks exactly three to keep from the kinds they hold and the kinds arriving; every Ware of the other kinds is discarded and earns nothing.
_Avoid_: Storage, warehouse, Holding Area (when meaning Wares)

**Culture**, **Science**:
Values a tile carries, mostly granted by **Buildings**. They are neither resources nor **Victory Points**, and are never spent. At the end of each **Era**, the **Players** with the most Culture on their **Territory** score Victory Points by place; tied Players share the higher place. Science scores nothing: its total on a Player's Territory earns them **Technologies**.
_Avoid_: Culture points, science points

**Military**:
A value a tile carries, mostly granted by Barracks and Walls, counted as a total over a **Player**'s **Territory**. Like **Culture** and **Science**, it is neither a resource nor **Victory Points**, and is never spent. It protects against **Barbarians**.
_Avoid_: Army, strength, military points

**Barbarian**:
A card revealed when each **Era** begins, naming a penalty: a loss of **Gold**, goods or **Victory Points**, never of tiles. When the Era ends, the **Players** with the least **Military** suffer it, all of them on a tie.
_Avoid_: Raid, invasion, attack

**Technology**:
A lasting advantage a **Player** learns, not a tile: it is never in the **Market** or the **Holding Area**. Each time the Science on their **Territory** reaches the next threshold, the Player learns one Technology of their choice among those of the current or an earlier **Era** whose prerequisite they have learned. A Technology has at most one prerequisite.
_Avoid_: Tech, research, knowledge, advance

### Participants

**Player**:
A human who takes part in a game and leads one dynasty. Every seat in the first version is a human Player.
_Avoid_: User, account, seat

**Host**:
The **Player** whose game instance runs the online session that the other Players join by invitation.
_Avoid_: Server, room owner, lobby leader

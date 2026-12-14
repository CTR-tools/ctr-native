# Custom Adventures

A new Adventure can be the original campaign, a randomized one or one you arrange
yourself: where each warp pad leads, what each event rewards, what opens each warp pad,
garage and gate, and which bosses wait in the garages. You can also load and share
arrangements as TOML files.

A custom Adventure always starts in a state that can be completed: the final challenge
and every reward can be reached.

## Getting started

1. Enable **Expanded Options** under **Adventure** in the in-game **Options Config**
   menu, or set `expanded_options = true` in the `[Adventure]` section of `config.ini`.
2. Start a **New Adventure** and choose difficulty, players and characters.
3. On **Adventure Options**, arrange the Adventure with the options below.
4. Select **Start Adventure** and enter your name.

![Adventure Options with Chaos, Randomize, Customize, Surprise Mode and the configuration files](images/adventure-options.jpg)

| Option                                         | What it does                                                                               |
|------------------------------------------------|--------------------------------------------------------------------------------------------|
| **Chaos**                                      | Turns [Chaos mode](CHAOS.md) on for this Adventure; **Chaos Setup** then appears below it. |
| **[Randomize](#randomize)**                    | Shuffles the original campaign.                                                            |
| **[Customize](#customize)**                    | Edits the current arrangement by hand, including one you just randomized or loaded.        |
| **[Surprise Mode](#surprise-mode)**            | Hides destinations and rewards until you discover them.                                    |
| **[Load Configuration](#saved-adventures)**    | Replaces the arrangement with one of your saved Adventures.                                |
| **[Save Configuration](#saved-adventures)**    | Adds the current arrangement to your saved Adventures.                                     |
| **Start Adventure**                            | Begins. If you change nothing, you play the original campaign.                             |

**The arrangement is fixed once the Adventure starts.** To change it, create another one.

## Randomize

Choose what to shuffle and select **Apply**. Randomize always starts from the original
campaign, so it replaces earlier changes; apply it again for a different result.

![Randomize with its options and Apply](images/adventure-randomize.jpg)

| Option             | Default | Effect                                                                                                                 |
|--------------------|---------|------------------------------------------------------------------------------------------------------------------------|
| **Destinations**   | On      | Deals tracks, gem cups and crystal arenas out among all the warp pads. Nothing repeats until everything has been used. |
| **Gem Cup Tracks** | On      | Gives each gem cup four different tracks, if enough are available.                                                     |
| **One Lap Gem Cups** | Off   | Every race of the gem cups lasts one lap instead of three.                                                             |
| **Rewards**        | On      | Shuffles trophies, tokens, relics and gems among all the events.                                                       |
| **Key Positions**  | On      | Lets boss keys move too. With Rewards off, each key trades places with another reward.                                 |
| **Requirements**   |         | What opens **Portals** (on), **Boss Garages** (on) and **Gates** (off).                                                |
| **Bosses**         |         | Shuffles **Boss Characters**, **Boss Weapons** and **Boss Tracks** separately. All on, Oxide included.                 |
| **Track Pool**     |         | Which tracks can be drawn; see below.                                                                                  |

A warp pad offers the events its destination supports: trophy race, CTR Challenge and
Relic Race on most tracks, a crystal challenge in an arena, and the cup itself for a
gem cup.

Randomized requirements only ask for rewards you can already have, and each boss usually
asks for more than the previous one. Requirements left off stay original, with two
differences:

- Bosses count trophies from any hub: 4, 8, 12 and 16.
- A requirement that could no longer be met is lowered, or replaced if nothing of that
  kind can be won.

### Track Pool

| Option                        | Default       | Effect                                                                                                                                                                                       |
|-------------------------------|---------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Retail Tracks**             | On            | Includes the original tracks.                                                                                                                                                                |
| **Custom Tracks**             | All with bots | **All with bots** includes every active [custom track](CUSTOM_TRACKS.md) with a detected bot path. **All complete** also requires CTR letters and Relic Race support. **Off** excludes them. |
| **Choose Custom Tracks**      | All on        | Lists the custom tracks allowed above, to turn off those you do not want. Your choices last until you close the game and only affect Randomize.                                              |
| **Ensure Gem Cups**           | On            | Every gem cup gets a warp pad, even with a large pool.                                                                                                                                       |
| **Ensure Crystal Challenges** | On            | The same for the four crystal arenas.                                                                                                                                                        |

**No tracks in the pool** means that the options need tracks but none is allowed.

## Customize

Customize works on a copy of the current arrangement. Nothing changes until you select
**Apply**; leaving with changes not applied asks for confirmation.

- **Warp pads:** choose a hub, then a warp pad. Change its **Destination**, turn its events
  on or off and choose the reward of each. A relic race has one reward for each
  time: sapphire, gold and platinum. A gem cup also lists its four tracks. Changing
  the destination adapts the events. At least one event stays on.
- **Requirements** open the warp pad. **Challenge Requirements** open its CTR Challenge
  and Relic Race after the trophy race is won.
- **Garages:** choose the boss **Character**, whose **Boss Weapons** they use, the track,
  the reward and the requirements. The boss can be any character, including locked and
  [custom](CUSTOM_CHARACTERS.md) ones. Oxide's garage has no reward to choose, and also
  holds the requirements of the final challenge.
- **Gates:** choose what opens the doors between hubs and the gem cup room.
- **One Lap Gem Cups:** every race of the gem cups lasts one lap instead of three. Other races
  keep three laps.

Each requirement can ask for up to four different things: trophies, keys, sapphire, gold
or platinum relics, gems, and CTR tokens by color.

Two warp pads can lead to the same place; the screen names the other hub.

![A warp pad in Customize, with its destination, events, rewards and requirements](images/adventure-customize-portal.jpg)

### When Apply is not available

The bottom of the screen names the first requirement in the way, how much it asks for and
how much can be won. Edit it yourself, or select **Fix Requirements**: it lists each
requirement it would lower, before and after, and changes them only if you confirm.

![Customize naming the requirement that blocks the Adventure](images/adventure-customize-blocked.jpg)

## Surprise Mode

Available once the Adventure is custom. Both options are off by default:

- **Portals:** a warp pad shows **??????** instead of its destination, and no rewards, until
  you first enter it.
- **Rewards:** each reward stays hidden until you win it.

Hidden rewards appear as a crate with a question mark, on warp pads and in the pause menu.
Requirements are always visible, and garages never hide their boss. What you discover is
saved with the Adventure.

![A warp pad with a hidden destination and the question mark crate](images/adventure-surprise-mode.jpg)

## Playing a custom Adventure

- Warp pads show the rewards left to win and everything needed to open them. Closed garages
  and gates show their requirements too.
- The hub's pause menu lists the rewards of every warp pad, with an extra page for the
  gem cup room.
- Completion counts every reward once, plus Oxide's two races, up to 101%.
- Requirements can open hubs in a different order from the original campaign. Going
  through a gate early is not a mistake.

![The hub pause menu listing the rewards of each warp pad](images/adventure-pause-rewards.jpg)

## Saved Adventures

**Save Configuration** asks for a name and, if you like, an author, then keeps the
arrangement so that **Load Configuration** can offer it for any new Adventure. Each save adds
a new entry, even under a name already used.

To change one, open **Options Config > Custom Content > Manage > Adventures** from the main
menu. There you can edit its name and author, **Customize** its arrangement or delete it.
Adventures you have already started are not affected.

An entry that cannot be used, for example because a custom track is missing, stays in the
list with the [reason](#messages). Install the track to use it again, or delete the entry.

The entries are the files in the `custom-adventures/` folder next to `config.ini`. Each is named
after its Adventure, with a number if several share the name, and is renamed along with it.

### From an Xdelta patch

Some patches replace the tracks of the whole Adventure.
[Import](CUSTOM_CONTENT.md#import-from-an-xdelta-patch) one and, after its tracks and
characters, **Review Adventure** lets you include its Adventure and change its name and author.
**Confirm import** adds it to your saved Adventures together with everything else. Open it from
**Custom Content > Manage > Adventures** to see or edit where everything leads.

- The warp pads of the four hubs and the five garages play the patch's tracks, and the gem cups
  race the same warp pads as before. Everything else stays as in the original campaign, though
  requirements that a track cannot meet are lowered.
- The patch's bosses wait in the garages, with the weapons of the original ones. A boss whose
  character you do not install is replaced by the racer of the game it is based on.
- Every track the Adventure uses must be installed, in this import or an earlier one. Otherwise the
  review names the first one that is missing, and the Adventure cannot be included.
- To get the Adventure again, import the patch again. Tracks and characters already installed are
  left out, so you can confirm with only the Adventure.

## Share

Every [saved Adventure](#saved-adventures) is a `.toml` file in `custom-adventures/`, with the name
of the Adventure. Send it to someone else to give them the same Adventure, including a randomized
one.

To add a file you received, open **Options Config > Custom Content > Import > Adventure TOML** from
the main menu and choose it, or copy it into `custom-adventures/`. It joins your saved Adventures,
ready for **Load Configuration**. An Adventure without a name takes the one of its file, and
importing a file twice adds it twice.

The file holds destinations, events, rewards, requirements, bosses and One Lap Gem Cups. It does not hold your
progress, difficulty, characters, Chaos rules or Surprise Mode choices.

**Custom content is not included.** Whoever imports the file needs:

- **Custom tracks** with the same `id` in `track.ini`, or, for tracks without one, in a folder
  with the same name. A missing track makes the file unusable.
- **Custom bosses**, optionally. If one is missing, the retail character it is based on takes
  its place, with no warning.

The file can be edited with a text editor. Save the original campaign for a complete
example; every field is described in the
[TOML format](../CUSTOM_ADVENTURES_IMPLEMENTATION.md#toml-format).

### Messages

If a file cannot be used, nothing changes and the screen says why:

| Message                                | Meaning                                                                           |
|----------------------------------------|-----------------------------------------------------------------------------------|
| **Track not installed**                | Install the custom track it names. Only the first missing one is shown.           |
| **Line 12: ...**                       | That line has a mistake.                                                          |
| **This Adventure cannot be completed** | The file is correct, but some reward or the final challenge can never be reached. |
| **Adventure rules cannot be used**     | The file could not be opened.                                                     |

## Saves and backups

Progress is saved in the usual slots, in `memcards/slot0`, where the lower border of a
custom Adventure's slot shows its name, if you saved or loaded it with one. Without a name it
reads **Random** if you only randomized it, or **Custom**. Each custom Adventure also has
its own file there, such as `BASCUS-94426-ADVENTURE1.toml` for the first slot.

**To back up or move your saves, copy the whole `slot0` folder.** The save does not load
without its TOML file, and refuses one that was edited:

| Message when loading                 | What to do                                                       |
|--------------------------------------|------------------------------------------------------------------|
| **Adventure rules file is missing**  | Restore the slot's TOML file from a backup.                      |
| **Adventure rules file was changed** | Restore the original file. A started Adventure cannot be edited. |
| **Adventure rules cannot be used**   | Usually a custom track was removed. Install it again.            |

The save itself is kept, so the Adventure works again once the problem is solved.

## Limitations

- The check that an Adventure can be completed follows requirements and rewards. It does
  not prove that a custom track is raceable or that its bots can finish.
- If beating a boss unlocks the boss of another hub, that boss is introduced with your next
  reward. Saving and reloading before then skips the introduction.
- Oxide has no defeat scene when he is beaten in another boss's garage.

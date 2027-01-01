# What Jenny can tell

One text file for each pack, and `jenny.txt` for her own things, which every toy has for ever.

| File | What | Made with |
| --- | --- | --- |
| `jenny.txt` | her own jokes, stories and fun facts | `python tools/make_defaults.py`, then flash the toy |
| `cats_1.txt`, `dinosaurs_1.txt` ... | a pack, which the app brings to her | `python tools/make_topic.py --app FOLDER_OF_THE_APP` |

A pack begins with how it is called:

    topic: dinosaurs        its own short name, the same for Dinosaurs 1, 2, 3 ...
    number: 1               which pack of this topic
    revision: 1             goes up when the same pack is made again
    says: dinosaur          as in: a dinosaur joke
    about: dinosaurs        as in: a joke about dinosaurs
    heard: dino, t rex      other words of a child for it (may be left out)

Then the lists, each text on a line of its own: `[joke]`, `[story]`, `[fun_fact]`, `[rhyme]`, `[song]`.

- No text may be in two files. Both tools stop when one is, also when only capitals or commas differ.
- Plain letters and punctuation only. Write numbers as words.
- Facts must be true: check each one before it goes in.
- Stories, jokes and facts only. What she says to a child who is sad, hurt or in danger is never in a pack.

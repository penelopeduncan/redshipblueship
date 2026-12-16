### Custom Music

We support importing custom [Seq64](https://github.com/sauraen/seq64) files to replace the in game music and fanfares (Sound effect and instrument replacement is currently not supported).

First you will need to prepare a folder with the desired sequences. Every sequence requires two files with the same name and different extensions - a `.seq` Seq64 file and a `.meta` plaintext file. These files can be categorically nested in folders if desired, - Retro will recursively search each subfolder it finds.

The `.meta` file requires two lines - the first line is the name that will be displayed in the SFX editor, and the second line is the instrument set number in `base16` format. For example, if there is a sequence file `Foo.seq` then you need a meta file `Foo.meta` that could contain:
```
Awesome Name
C
```

Once you have prepared your sequences folder:
1. Download and open [Retro](https://github.com/HarbourMasters/retro/releases). 
1. Choose the "Create OTR" option. 
1. Choose the "Custom Sequences" option.
1. Using the file selection screen, choose the sequences folder you prepared in the previous instructions.
1. Click the "Stage Files" button.
    (*NOTE:* SoH can handle 1024 custom sequence in total. This includes the original music. Keep that in mind!)
1. Click the "Finalize OTR" text in the green footer.
1. Click "Generate OTR" and, using the file selection screen, save the file to the `mods` folder of your SoH installation.
    - This `mods` folder should be in the same folder as your `oot.o2r` file.

Assuming you have done everything correctly, boot up SoH and select the SFX Editor from the enhancements dropdown menu. You should now be able to swap out any of the in game sequences/fanfares for the sequences added in your newly generated OTR file. If you have any trouble with this process, please reach out in the support section of the Discord.

#### Custom sound fonts (RedShipBlueShip)

A music pack can bring its own sound fonts (`custom/fonts/...`), and a streamed track names its font by checksum. Each game numbers custom fonts after its own: Ocarina of Time has 38 and Majora's Mask 41. Majora's Mask also sees the packs Ocarina of Time has mounted from `mods/`, in addition to its own `mods/mm`, so its custom font count is the sum of both. Both games carry a sound font id in 16 bits (issues #1743 and #1467), so a very large pack no longer runs out at about 215 custom fonts, where tracks used to play silent or with the wrong instruments.

Limits that remain, as in Ship of Harkinian and 2Ship2Harkinian:
- A streamed track whose font would get id 65535 or more is left out, and the log says `Font limit (0xFFFF) exceeded`.
- The audio caches keep font ids in signed 16 bits, so a font with id 32768 or more is never found in a cache and plays silent.
- Ocarina of Time keeps at most 512 permanently loaded fonts and sequences in one session; past that, newly played custom fonts are silent until the game restarts. Majora's Mask sizes this table to fit every font and sequence it found.
- A sequence that names a font id the game does not have plays those notes silent.

# Character script gate (after setup3)

Separate fixture after verified Stage visibility. Compile existing synthetic_mission.cpp with both JET2_SYNTHETIC_STAGE_VISIBILITY and JET2_SYNTHETIC_CHARACTER_SCRIPT, using new generator `generate_boot_character_script.py --out <new-directory>`. The original setup2 and setup3 preprocessed output is byte-identical with macros off or visibility-only. No original player assets, voice, soundtrack or scripts. Generated path names match FileManager lookup only.

## Actual flow

The new Mission.bin adds exactly three **nonblocking** commands (Cmd stride 0x54, OffCnt at header+0x184). Conditions/writes are encoded mission flags as actually consumed by CSaveData, list 0, index 0x1A5/6/7, value at bit19. The test only reads the flags, never sets one to force progress.

1. CMD_LOADCHARACTER (45, argument0=character id0) when loaded flag clear: original RunCmds calls FileQueue(PLAYER) then checks FileCheck and RegisterResource, sets flag. Original PlayerFileLoaders path loads shared NSizeCom.bin (class1), Beat.bin, Beat.dat, p_cmn.dat (id10), pv_beat.dat (id11).
2. CMD_WAIT (87, argument0=1 second) when loaded flag set/wait flag clear: pendingWaitFrames=60. No wall-clock game timing is implied; the oracle counts precisely 60 original scheduler ticks and verifies the decrement each frame.
3. CMD_FREECHARACTER (59, argument0=id0) when wait flag set/free flag clear: original ResourceManager::FreeResource unlinks actual resource and calls FileFree. Assert removal of loaded character/shared animation records, refs, texture, both sound banks, FileCheck false. No player spawned; clean shutdown required.

## Fictional resource schema

- Shared BIN four sections: stats (maxStamina101), motion0 two synthetic translation keys, camera absent, table comboStarts[0]=7. Character BIN overrides stats (137) and motion1 (second frame X=.375), table/motion0 fallback to shared. Stats include valid finite synthetic points; no collider parts and not adequate to run player physics.
- DAT ten section slots, first part key, second independent triangle model (rigid XYZ/normal/UV), eighth-index texture BC1, other sections absent. It exercises CLayeredModel Create and texture registration, **not** a skinned renderable stock character. The oracle checks actual matrix/mesh ownership and FileGet identity, raw texture existence; no draw.
- Silent mono PCM16 22050 Hz records using the validated SE fixture format. Banks10/11 count36/26 within actual g_bankRecords0/g_bankRecords4 bounds. No reconstruction of original music/voices. Assert actual WavInfo and manager pointers, not merely loader flags.

## Verification/evidence

- GCC host ASan/UBSan -Werror: `JET2_CHARACTER_SCRIPT_FIXTURE_HOST PASS: mission command flags, shared/character motion+stats+tables, model/texture, two silent banks`. Existing real parser code validates malformed/truncated files; native numeric values checked. Source-only test inputs. Additional fixture bytes ~47.6 KB (including updated Mission.bin).
- GCC host syntax check of real staged types and new harness: PASS. Preprocessed original setup2 and setup3 unchanged: PASS. PPC/Xenia execution pending.
- Guest required markers:
  - `JET2_SYNTHETIC_CHARACTER_SCRIPT LOAD: original CMD45, native shared/character resources and live banks`
  - `JET2_SYNTHETIC_CHARACTER_SCRIPT WAIT_FREE: 60 actual ticks, original CMD59, resources and flags`
  - `JET2_SYNTHETIC_CHARACTER_SCRIPT PASS: stock mission script, real character resources, wait/free and clean shutdown`
- The gate exercises script/asset/service dependencies moving toward CPlayer. It cannot prove the original character or gameplay run, camera, physics, title, sound output or frame rate. A separate actual player construction gate needs complete synthetic motion/model/part/physics data and verified coordinate/start logic.


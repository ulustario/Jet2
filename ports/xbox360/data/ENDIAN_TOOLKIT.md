# Toolkit endian condiviso

La sorgente canonica è src/JSRF/Files/Xbox360Disc.hpp, usata dai decoder e dal loader delle rotaie.
- View::integer(offset, Order::Little/Big, value): interi signed/unsigned 8/16/32/64; lettura non allineata.
- View::floating(offset, order, value): IEEE754 float o double.
- Writer::integer / Writer::floating: scrivono su un buffer di destinazione esplicito, non modificano i file originali.
- View::fits / View::array: controllo confini e moltiplicazioni senza overflow.
- Le funzioni restituiscono false senza modificare il valore o il buffer se il campo non è interamente accessibile.
- Le letture le16/le32/f32 preesistenti restano compatibili. Il nuovo toolkit non sostituisce le regole del formato:
  offset, indici, pixel compressi e shader richiedono un significato esplicito, non uno swap globale.

Test C++17 host con warning come errori, ASan/UBSan, fixture sintetiche inclusi signed, float, 64 bit, scrittura e lettura.
Per validazione target, eseguire le stesse operazioni con input runtime in Xenia e su console reale.

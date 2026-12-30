# Character icon e ending texture
- Reader singolo e current char: dopo FinishRead i tre gruppi (2 texture, 3 part key e 3 model) sono prevalidati con dimensione esatta. Stesso lifecycle CharIconRecord e state 9, copie possedute dall'icona, rollback delle texture.
- Ending texture: fino a 5 entry, zero per slot mancante come originale; niente doppio swap dei pixel.
- Test sintetico disallineato e malformed in icon_ending_endian_test.cpp. GCC17 -Wall -Wextra -Werror syntax PASS; strict native32_endian su IconAndSprNormLoaders e CacheCarEndingFiles PASS; runtime host/PPC ancora da eseguire.
- Restano stage objects/cars, effetti, enemy/people, mark, mission/event/talk (audio in filone dedicato), nonché dati non ancora verificati con disco reale. Nessuna GHA avviata.

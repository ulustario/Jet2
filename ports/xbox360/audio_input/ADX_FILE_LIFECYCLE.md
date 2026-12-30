# ADX file lifecycle e fallimento reale

Due proprietari CVFS: ADXXB_SetupDvdFs e ADXSTM_Init. Il target mantiene
due riferimenti, così ADXSTM_Finish non chiude i file ancora posseduti da LSC
prima di ADXXB_ShutdownDvdFs. Il fallback file è sempre nativo. Se allocazione
stream fallisce dopo open, chiude il relativo handle. Dimensioni/slot stream
validati e arrotondamento settori senza overflow.

ADXT_StartFname: il sorgente ricostruito chiamava Unlock due volte su open
fallito. Il target riserva handle mentre apre e pubblica solo dopo successo;
in errore ripristina used, ercode=-1, unlock una sola volta e inoltra il
messaggio. Il nuovo probe init esercita anche nome vuoto senza alcun file
e verifica codice errore e worker ancora attivi. Non usa asset né musica.
Sintassi completa CRI LP64/32 freestanding e probe C++ PASS.

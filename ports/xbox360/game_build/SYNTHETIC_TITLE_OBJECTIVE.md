# Checkpoint host: obiettivo piano originale (non integrato)

Variante distinta del live B55. Un solo PlaneRegionSource artificiale:
p0(-2,-1,-0.25), p1(2,-1,-0.25), p2(2,2,-0.25), p3(-2,2,-0.25).
Le due triangolazioni originali producono normale -Z. Il player sintetico
viaggia a +Z con x=1,y=0, attraversando tra sample10 (-0.272829) e 11
(-0.133038). CMD92 crea la regione0 dopo le risorse; CMD72 attende flag
created, listener opcode1 controlla controllerIndex0 (slot player, non
porta fisica2), writes flag HIT. CMD93 dopo WAIT60 richiede HIT, libera
regione; CMD77 è subordinato a FREED, quindi non può completare senza
obiettivo. Nessun input o flag forzato.

CActMan::ActionExec testa regioni prima di Exec0, in cui il vero CPlayer
aggiorna segmento da lastPosition/current; la fisica Exec1 produce la
posizione successiva. Dopo l'attraversamento la regione deve quindi
segnalare hit e listener con il ritardo naturale dello scheduler (verifica
effettiva da implementare separatamente nel guest, senza anticipare
hit o cancellarlo nello stesso tick).

Il test host compila PlaneRegionManager.cpp originale e CollisionPlane/MMath
preparati nativi; MissionBin normalizzato, una sola regione, 10 comandi
e listener, 12 segmenti dalla traiettoria B55; un hit in avanti, nessun hit
neutro/inverso/fuori lato, indice0, distruzione delle due liste. ASan/UBSan
PASS. La fixture host inizializza kind/id del suo membro, il vero CPlayer
fa affidamento solo su controllerIndex. Non presumere ulteriori semantiche
di kind/id o correggerle senza evidenza. Difetto originale: TestMembers
non incrementa used, quindi più regioni condividono buffer; resta fuori
da questo checkpoint a regione singola.

Nessuna modifica alla produzione o ai gate live/reconnect. Variante XEX e
workflow separati, oracolo guest read-only e verificatore indipendente
implementati; test effettivo Xenia ancora da eseguire dopo i gate precedenti.
Nessun asset commerciale, solo silenzio.

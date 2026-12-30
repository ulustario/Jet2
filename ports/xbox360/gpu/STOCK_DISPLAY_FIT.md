# Aspect-fit dello stock su display fisico

Il profilo iniziale del gioco rende a 640×480, 4:3, 60 tick, senza
migliorie grafiche. Su display fisico 1280×720 FIFO il compositore
aspect-fit mostra 960×720, pillarbox a sinistra/destra da 160 px.
Non innalza la risoluzione interna né deforma l'immagine.
Il solo EndFrame fisico usa fit_display_extent; il gate offscreen
compose conserva i parametri e oracle 48×32 su 64×64 invariati.
Test static_assert include stock 4:3, 720p, downscale 1080p,
ritratto, arrotondamento, e rifiuto oltre 1920×1080.
Hardware smoke seconda metà usa texture sintetica 320×240 e richiesta
640×480 per osservare rapporti corretti; prima metà resta 16:9 pieno.
Host syntax entrambi i percorsi PASS, fisico da provare.

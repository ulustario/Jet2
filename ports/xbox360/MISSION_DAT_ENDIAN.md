# Mission.dat
- FileManager::readMissionDat target PPC32 usa un decoder bounded prima di creare batch. Indici unici, sentinel signed, size relativo al record e matrice native.
- Mesh originale tramite ModelNodes bounded; AppendMesh riceve DWORD/WORD nativi. Verifica layout 0x1206, stride 32, primitive triangle list e capienza batch 65536/262144 prima delle copie. Cleanup CPU e CBufferEntryList su failure.
- Desktop invariato (helper native32 specifico). Strict raw FileManager PASS. Test sintetico disallineato/malformed GCC17 syntax PASS; runtime host/PPC ancora da fare. Mission.bin e script nested restano da integrare.

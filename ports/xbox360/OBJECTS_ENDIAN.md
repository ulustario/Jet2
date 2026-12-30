# StageObj / CarObj .dat e collision tree
- Loader DAT reali state 0x17 e datHeld. 2 texture, 1 oppure 2 model group bounded, CModel e draw modes originali, shared device StageObj. Verifica riferimenti texture dal medesimo ModelBits originale. Texture raw/BC invariata, model native via ModelNodes.
- CollisionTreeNode/Source, vertices e packed triangle scalar DWORD; piano senza overlap/ciclo, indice vertex verificato. WideCopyCollisionTree crea copia PPC32 con puntatori rebased una sola volta, anche con source condivisa. Non ancora chiamato dai BIN.
- StageObj/CarObj BIN sono ancora da integrare: recordTable, path/children, tag/box payload differenti. Non dichiarare intero loader conforme. 
- GCC17 syntax test + strict raw native32 helper per EffectAndStageObjFiles, CacheCarEndingFiles, StageObjectHelpers PASS. Runtime host/PPC pending, nessuna GHA.

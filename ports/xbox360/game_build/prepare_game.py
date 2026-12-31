#!/usr/bin/env python3
"""Inventario riproducibile dei sorgenti reali Jet2 per Xbox 360 (nessuna build desktop)."""
import argparse
from collections import Counter
import hashlib
import importlib.util
from native32_math import apply_header_fixups, apply_unit_fixups
from native32_core import apply_core_fixups
import json
from pathlib import Path
import re

UNITS = ("JSRF/", "MUSASHI/", "CRI/", "XDK/Uuid/")
ACTOR_ORIGINAL = (
    "JSRF/Actor/ArmKaijinStates.cpp",
    "JSRF/Actor/BenzAnimation.cpp",
    "JSRF/Actor/BenzSlots.cpp",
    "JSRF/Actor/CAkumu.cpp",
    "JSRF/Actor/CArmKaijin.cpp",
    "JSRF/Actor/CArmed.cpp",
    "JSRF/Actor/CBenz.cpp",
    "JSRF/Actor/CBouncingStageObjects.cpp",
    "JSRF/Actor/CCarGroup.cpp",
    "JSRF/Actor/CExpandingBlast.cpp",
    "JSRF/Actor/CFireKaijin.cpp",
    "JSRF/Actor/CFlameJet.cpp",
    "JSRF/Actor/CHarrier.cpp",
    "JSRF/Actor/CHayashi.cpp",
    "JSRF/Actor/CHeli.cpp",
    "JSRF/Actor/CHomingTrail.cpp",
    "JSRF/Actor/CKeikan.cpp",
    "JSRF/Actor/CKeikan2.cpp",
    "JSRF/Actor/CKigurumi.cpp",
    "JSRF/Actor/CKnockableObject.cpp",
    "JSRF/Actor/CMissionObject.cpp",
    "JSRF/Actor/CPatcar.cpp",
    "JSRF/Actor/CPeople.cpp",
    "JSRF/Actor/CPeopleBird.cpp",
    "JSRF/Actor/CPlacedEnemy.cpp",
    "JSRF/Actor/CPlacedKigurumi.cpp",
    "JSRF/Actor/CPointWalker.cpp",
    "JSRF/Actor/CProjectile.cpp",
    "JSRF/Actor/CRibbon.cpp",
    "JSRF/Actor/CRouteWalker.cpp",
    "JSRF/Actor/CSearchLight.cpp",
    "JSRF/Actor/CSpreadingFire.cpp",
    "JSRF/Actor/CSquadEnemy.cpp",
    "JSRF/Actor/CStageCarObject.cpp",
    "JSRF/Actor/CSwingDoors.cpp",
    "JSRF/Actor/CSysPortalManager.cpp",
    "JSRF/Actor/CSysTeleporterManager.cpp",
    "JSRF/Actor/CTank.cpp",
    "JSRF/Actor/CTrackCar.cpp",
    "JSRF/Actor/CTrain.cpp",
    "JSRF/Actor/CTrainMachine.cpp",
    "JSRF/Actor/CZako.cpp",
    "JSRF/Actor/FireKaijinAnimation.cpp",
    "JSRF/Actor/FlameJetExec.cpp",
    "JSRF/Actor/HarrierSlots.cpp",
    "JSRF/Actor/HayashiAnimations.cpp",
    "JSRF/Actor/HeliAnimation.cpp",
    "JSRF/Actor/HeliStates.cpp",
    "JSRF/Actor/LightBeams.cpp",
    "JSRF/Actor/Missile.cpp",
    "JSRF/Actor/PatcarBlend.cpp",
    "JSRF/Actor/PatcarSlots.cpp",
    "JSRF/Actor/PlacedEnemyAnimations.cpp",
    "JSRF/Actor/Shot.cpp",
    "JSRF/Actor/SpreadingFireExec.cpp",
    "JSRF/Actor/SquadEnemyMotion.cpp",
    "JSRF/Actor/TankPose.cpp",
    "JSRF/Actor/TrackCarGroup.cpp",
)
PLAY_ORIGINAL = (
    "JSRF/Graffiti/CGraffitiPicker.cpp",
    "JSRF/Graffiti/CGraffitiTagBoard.cpp",
    "JSRF/Graffiti/CPlacedRobo.cpp",
    "JSRF/Graffiti/CRobo.cpp",
    "JSRF/Graffiti/CRoboBase.cpp",
    "JSRF/Graffiti/CSwitch.cpp",
    "JSRF/Graffiti/ColourPicker.cpp",
    "JSRF/Graffiti/GraffitiCamera.cpp",
    "JSRF/Graffiti/GraffitiListModels.cpp",
    "JSRF/Graffiti/GraffitiMenu.cpp",
    "JSRF/Graffiti/GraffitiMenuEditor.cpp",
    "JSRF/Graffiti/GraffitiMenuPages.cpp",
    "JSRF/Graffiti/GraffitiMenuPictures.cpp",
    "JSRF/Graffiti/GraffitiPicker.cpp",
    "JSRF/Graffiti/GraffitiSoulViews.cpp",
    "JSRF/Graffiti/GraffitiTagEdit.cpp",
    "JSRF/Graffiti/RoboBomb.cpp",
    "JSRF/Graffiti/RoboPhases.cpp",
    "JSRF/Graffiti/ShockRing.cpp",
    "JSRF/Hud/BallMarker.cpp",
    "JSRF/Hud/CCaption.cpp",
    "JSRF/Hud/CDirectionArrow.cpp",
    "JSRF/Hud/CMessageWindow.cpp",
    "JSRF/Hud/CMessageWindowManager.cpp",
    "JSRF/Hud/CPlayerBubble.cpp",
    "JSRF/Hud/CScrollingTransmission.cpp",
    "JSRF/Hud/CSpriteChild.cpp",
    "JSRF/Hud/CTagStaminaGauge.cpp",
    "JSRF/Hud/CTargetMarker.cpp",
    "JSRF/Hud/CTargetMarkerDraw.cpp",
    "JSRF/Hud/CTextBox.cpp",
    "JSRF/Hud/CTextBoxTransmission.cpp",
    "JSRF/Hud/CityPausePanel.cpp",
    "JSRF/Hud/MessageWindowCalls.cpp",
    "JSRF/Hud/MissionPausePanel.cpp",
    "JSRF/Hud/ResultGlyph.cpp",
    "JSRF/Hud/ScrollingText.cpp",
    "JSRF/Hud/StageScores.cpp",
    "JSRF/Hud/TextGlyphs.cpp",
    "JSRF/Hud/TotalGlyph.cpp",
    "JSRF/Hud/TrickName.cpp",
    "JSRF/Player/AirborneState.cpp",
    "JSRF/Player/CCarriedBall.cpp",
    "JSRF/Player/CManikin.cpp",
    "JSRF/Player/CPeopleShared.cpp",
    "JSRF/Player/CRailSlider.cpp",
    "JSRF/Player/HalfpipeSkate.cpp",
    "JSRF/Player/HalfpipeSkateState.cpp",
    "JSRF/Player/Pickups.cpp",
    "JSRF/Player/PlayerAnimation.cpp",
    "JSRF/Player/PlayerCollision.cpp",
    "JSRF/Player/PlayerCombo.cpp",
    "JSRF/Player/PlayerDamage.cpp",
    "JSRF/Player/PlayerEffects.cpp",
    "JSRF/Player/PlayerGrind.cpp",
    "JSRF/Player/PlayerHalfpipe.cpp",
    "JSRF/Player/PlayerHits.cpp",
    "JSRF/Player/PlayerItems.cpp",
    "JSRF/Player/PlayerMovement.cpp",
    "JSRF/Player/PlayerSkate.cpp",
    "JSRF/Player/PlayerSkateFrame.cpp",
    "JSRF/Player/PlayerStateTables.cpp",
    "JSRF/Player/RailModel.cpp",
    "JSRF/Stage/CAnimatedStageObject.cpp",
    "JSRF/Stage/CBarricade.cpp",
    "JSRF/Stage/CClothStageObject.cpp",
    "JSRF/Stage/CFadingModel.cpp",
    "JSRF/Stage/CFallingStageObjects.cpp",
    "JSRF/Stage/CFlyingModel.cpp",
    "JSRF/Stage/CMotionStageObject.cpp",
    "JSRF/Stage/CMotionStageObjects.cpp",
    "JSRF/Stage/CPlacedBarricade.cpp",
    "JSRF/Stage/CShatteringStageObjects.cpp",
    "JSRF/Stage/CStage.cpp",
    "JSRF/Stage/CStageChildObject.cpp",
    "JSRF/Stage/CStageHitEffect.cpp",
    "JSRF/Stage/CStageHitObject.cpp",
    "JSRF/Stage/CStageObjectManager.cpp",
    "JSRF/Stage/CStageParentObject.cpp",
    "JSRF/Stage/CTower.cpp",
    "JSRF/Stage/CTumblingStageObjects.cpp",
    "JSRF/Stage/CWaterStageObject.cpp",
    "JSRF/Stage/Explosion.cpp",
    "JSRF/Stage/FallingStageObjectsExec.cpp",
)
PLAY_BATCH = (
    "JSRF/Graffiti/CGraffitiPicker.cpp",
    "JSRF/Graffiti/CGraffitiTagBoard.cpp",
    "JSRF/Graffiti/CPlacedRobo.cpp",
    "JSRF/Graffiti/CRobo.cpp",
    "JSRF/Graffiti/CRoboBase.cpp",
    "JSRF/Graffiti/CSwitch.cpp",
    "JSRF/Graffiti/ColourPicker.cpp",
    "JSRF/Graffiti/GraffitiCamera.cpp",
    "JSRF/Graffiti/GraffitiListModels.cpp",
    "JSRF/Graffiti/GraffitiMenu.cpp",
    "JSRF/Graffiti/GraffitiMenuEditor.cpp",
    "JSRF/Graffiti/GraffitiMenuPages.cpp",
    "JSRF/Graffiti/GraffitiMenuPictures.cpp",
    "JSRF/Graffiti/GraffitiMenuTypes.cpp",
    "JSRF/Graffiti/GraffitiPicker.cpp",
    "JSRF/Graffiti/GraffitiSoulViews.cpp",
    "JSRF/Graffiti/GraffitiTagEdit.cpp",
    "JSRF/Graffiti/GraffitiTagSave.cpp",
    "JSRF/Graffiti/RoboBomb.cpp",
    "JSRF/Graffiti/RoboPhases.cpp",
    "JSRF/Graffiti/ShockRing.cpp",
    "JSRF/Hud/BallMarker.cpp",
    "JSRF/Hud/CCanCounter.cpp",
    "JSRF/Hud/CCaption.cpp",
    "JSRF/Hud/CDirectionArrow.cpp",
    "JSRF/Hud/CLapCounter.cpp",
    "JSRF/Hud/CMessageWindow.cpp",
    "JSRF/Hud/CMessageWindowManager.cpp",
    "JSRF/Hud/CNumberPair.cpp",
    "JSRF/Hud/CPlayerBadges.cpp",
    "JSRF/Hud/CPlayerBubble.cpp",
    "JSRF/Hud/CRacePlace.cpp",
    "JSRF/Hud/CResultCounters.cpp",
    "JSRF/Hud/CScoreCounter.cpp",
    "JSRF/Hud/CScrollingTransmission.cpp",
    "JSRF/Hud/CSpriteChild.cpp",
    "JSRF/Hud/CStaminaGauge.cpp",
    "JSRF/Hud/CTagStaminaGauge.cpp",
    "JSRF/Hud/CTargetMarker.cpp",
    "JSRF/Hud/CTargetMarkerDraw.cpp",
    "JSRF/Hud/CTextBox.cpp",
    "JSRF/Hud/CTextBoxTransmission.cpp",
    "JSRF/Hud/CTextRenderer.cpp",
    "JSRF/Hud/CTotalCounter.cpp",
    "JSRF/Hud/CityPausePanel.cpp",
    "JSRF/Hud/ComboScore.cpp",
    "JSRF/Hud/MessageWindowCalls.cpp",
    "JSRF/Hud/MissionPausePanel.cpp",
    "JSRF/Hud/ResultGlyph.cpp",
    "JSRF/Hud/ScrollingText.cpp",
    "JSRF/Hud/SoulNumber.cpp",
    "JSRF/Hud/SpeedGauge.cpp",
    "JSRF/Hud/StageScores.cpp",
    "JSRF/Hud/TextGlyphs.cpp",
    "JSRF/Hud/TotalGlyph.cpp",
    "JSRF/Hud/TrickCounter.cpp",
    "JSRF/Hud/TrickName.cpp",
    "JSRF/Player/AirborneState.cpp",
    "JSRF/Player/CCarriedBall.cpp",
    "JSRF/Player/CManikin.cpp",
    "JSRF/Player/CPeopleShared.cpp",
    "JSRF/Player/CRailSlider.cpp",
    "JSRF/Player/HalfpipeSkate.cpp",
    "JSRF/Player/HalfpipeSkateState.cpp",
    "JSRF/Player/Pickups.cpp",
    "JSRF/Player/PlayerAnimation.cpp",
    "JSRF/Player/PlayerCollision.cpp",
    "JSRF/Player/PlayerCombo.cpp",
    "JSRF/Player/PlayerDamage.cpp",
    "JSRF/Player/PlayerEffects.cpp",
    "JSRF/Player/PlayerGrind.cpp",
    "JSRF/Player/PlayerHalfpipe.cpp",
    "JSRF/Player/PlayerHits.cpp",
    "JSRF/Player/PlayerItems.cpp",
    "JSRF/Player/PlayerMovement.cpp",
    "JSRF/Player/PlayerSkate.cpp",
    "JSRF/Player/PlayerSkateFrame.cpp",
    "JSRF/Player/PlayerStateTables.cpp",
    "JSRF/Player/RailModel.cpp",
    "JSRF/Stage/CAnimatedStageObject.cpp",
    "JSRF/Stage/CBarricade.cpp",
    "JSRF/Stage/CClothStageObject.cpp",
    "JSRF/Stage/CFadingModel.cpp",
    "JSRF/Stage/CFallingStageObjects.cpp",
    "JSRF/Stage/CFlyingModel.cpp",
    "JSRF/Stage/CMotionStageObject.cpp",
    "JSRF/Stage/CMotionStageObjects.cpp",
    "JSRF/Stage/CPlacedBarricade.cpp",
    "JSRF/Stage/CShatteringStageObjects.cpp",
    "JSRF/Stage/CStage.cpp",
    "JSRF/Stage/CStageChildObject.cpp",
    "JSRF/Stage/CStageHitEffect.cpp",
    "JSRF/Stage/CStageHitObject.cpp",
    "JSRF/Stage/CStageObjectManager.cpp",
    "JSRF/Stage/CStageObjectSet.cpp",
    "JSRF/Stage/CStageParentObject.cpp",
    "JSRF/Stage/CTower.cpp",
    "JSRF/Stage/CTumblingStageObjects.cpp",
    "JSRF/Stage/CWaterStageObject.cpp",
    "JSRF/Stage/Explosion.cpp",
    "JSRF/Stage/FallingStageObjectsExec.cpp",
    "JSRF/Stage/StageObjectHelpers.cpp",
)
PPC_NATIVE_ONLY = (
    "JSRF/Hud/CCanCounter.cpp",
    "JSRF/Hud/CLapCounter.cpp",
    "JSRF/Hud/CNumberPair.cpp",
    "JSRF/Hud/CPlayerBadges.cpp",
    "JSRF/Hud/CRacePlace.cpp",
    "JSRF/Hud/CResultCounters.cpp",
    "JSRF/Hud/CScoreCounter.cpp",
    "JSRF/Hud/CStaminaGauge.cpp",
    "JSRF/Hud/CTotalCounter.cpp",
    "JSRF/Hud/ComboScore.cpp",
    "JSRF/Hud/SoulNumber.cpp",
    "JSRF/Hud/SpeedGauge.cpp",
    "JSRF/Hud/TrickCounter.cpp",
    "JSRF/Actor/Ball.cpp",
)
FINAL_GAME_ORIGINAL = (
    "JSRF/Actor/CPeopleList.cpp",
    "JSRF/Actor/ChainAttack.cpp",
    "JSRF/Actor/ThrownPickup.cpp",
    "JSRF/Core/CLastStage.cpp",
    "JSRF/Effect/CParticleSystem.cpp",
    "JSRF/Event/CEventCamera.cpp",
    "JSRF/Event/FadeManagerExec.cpp",
    "JSRF/Event/PlayerCamera.cpp",
    "JSRF/Input/CPlayerInput.cpp",
    "JSRF/Input/PauseScreenInput.cpp",
    "JSRF/Input/RoboyMenuInput.cpp",
    "JSRF/Menu/CCharacterSelectOverlay.cpp",
    "JSRF/Menu/CCityMap.cpp",
    "JSRF/Menu/CCopSpawnView.cpp",
    "JSRF/Menu/CItemPicture.cpp",
    "JSRF/Menu/GarageMusicPage.cpp",
    "JSRF/Menu/PauseMapItems.cpp",
    "JSRF/Menu/PauseScreen.cpp",
    "JSRF/Menu/RoboyMenuFull.cpp",
    "JSRF/Mission/CNoiseTank.cpp",
    "JSRF/Mission/CTalkEvent.cpp",
    "JSRF/Mission/Countdown.cpp",
    "JSRF/Mission/MissionMachine.cpp",
    "JSRF/Mission/MissionObjectManager.cpp",
    "JSRF/Mission/NoiseTankGroup.cpp",
    "JSRF/Menu/OptionsPage.cpp",
    "JSRF/Menu/COptionsPage.hpp",
    "JSRF/Hud/CTextRenderer.cpp",
    "JSRF/Hud/CTextRenderer.hpp",
    "JSRF/Stage/CStageObjectSet.cpp",
    "JSRF/Event/PlayerCameraModes.cpp",
    "JSRF/Effect/CLensFlare.cpp",
    "JSRF/Event/CEventPlayer.cpp",
    "JSRF/Files/EventFiles.cpp",
    "JSRF/Mission/CMission.cpp",
)
FINAL_GAME_CORE = (
    "JSRF/Actor/CPeopleList.cpp",
    "JSRF/Actor/ChainAttack.cpp",
    "JSRF/Actor/ThrownPickup.cpp",
    "JSRF/Core/CLastStage.cpp",
    "JSRF/Effect/CParticleSystem.cpp",
    "JSRF/Effect/FixedLightDirections.cpp",
    "JSRF/Effect/RibbonTrail.cpp",
    "JSRF/Event/CEventCamera.cpp",
    "JSRF/Event/Event.cpp",
    "JSRF/Event/FadeManagerExec.cpp",
    "JSRF/Event/PlayerCamera.cpp",
    "JSRF/Files/CFlagList.cpp",
    "JSRF/Files/EffectModels.cpp",
    "JSRF/Files/EffectTables.cpp",
    "JSRF/Files/TalkEventFiles.cpp",
    "JSRF/Input/CPlayerInput.cpp",
    "JSRF/Input/ClearScreenInput.cpp",
    "JSRF/Input/PauseScreenInput.cpp",
    "JSRF/Input/RoboyMenuInput.cpp",
    "JSRF/Input/VersusModeSelectInput.cpp",
    "JSRF/Menu/CCharacterSelectOverlay.cpp",
    "JSRF/Menu/CCityMap.cpp",
    "JSRF/Menu/CCopSpawnView.cpp",
    "JSRF/Menu/CItemPicture.cpp",
    "JSRF/Menu/GarageMusicPage.cpp",
    "JSRF/Menu/GridCursor.cpp",
    "JSRF/Menu/PauseMapItems.cpp",
    "JSRF/Menu/PauseScreen.cpp",
    "JSRF/Menu/RoboyMenuFull.cpp",
    "JSRF/Mission/CNoiseTank.cpp",
    "JSRF/Mission/CTalkEvent.cpp",
    "JSRF/Mission/Countdown.cpp",
    "JSRF/Mission/MissionMachine.cpp",
    "JSRF/Mission/MissionObjectManager.cpp",
    "JSRF/Mission/MissionOverlay.cpp",
    "JSRF/Mission/MissionOverlayObjects.cpp",
    "JSRF/Mission/MissionWindowInterface.cpp",
    "JSRF/Mission/MissionWindowParts.cpp",
    "JSRF/Mission/NoiseTankGroup.cpp",
    "JSRF/SharedTables.cpp",
    "JSRF/data_001CC118.cpp",
    "JSRF/data_001F97B4.cpp",
    "JSRF/data_0020CC6C.cpp",
    "JSRF/data_0021C9E0.cpp",
    "JSRF/data_0021D5D0.cpp",
    "JSRF/data_00227AD0.cpp",
    "JSRF/Graffiti/GraffitiMenuTypes.cpp",
    "JSRF/Menu/OptionsPage.cpp",
    "JSRF/Stage/CStageObjectSet.cpp",
    "JSRF/Menu/CClearScreen.cpp",
)
FINAL_PPC_ONLY = (
    "JSRF/Effect/CLensFlare.cpp",
    "JSRF/Event/CEventPlayer.cpp",
    "JSRF/Files/EventFiles.cpp",
    "JSRF/Files/FileManagerEnemies.cpp",
    "JSRF/Files/MarkDefaultFiles.cpp",
    "JSRF/Files/MotionFile.cpp",
    "JSRF/Input/PlayerRumble.cpp",
    "JSRF/Menu/CEndingPictures.cpp",
    "JSRF/Menu/CLogoScreen.cpp",
    "JSRF/Menu/CSaveMenu.cpp",
    "JSRF/Menu/CharacterGridMenu.cpp",
    "JSRF/Menu/MissionStartWindow.cpp",
    "JSRF/Menu/SaveMenu.cpp",
    "JSRF/Menu/VersusModeSelect.cpp",
    "JSRF/Menu/VersusTagDraw.cpp",
    "JSRF/Mission/CMission.cpp",
    "JSRF/Mission/MissionClock.cpp",
    "JSRF/Mission/TalkCharLive.cpp",
    "JSRF/Graffiti/GraffitiTagSave.cpp",
    "JSRF/Event/PlayerCameraModes.cpp",
    "JSRF/Hud/CTextRenderer.cpp",
)
NATIVE_REVERT = frozenset(ACTOR_ORIGINAL + PLAY_ORIGINAL + PPC_NATIVE_ONLY + FINAL_GAME_ORIGINAL + ("JSRF/Player/PlayerHelpers.cpp", "JSRF/Event/ActMan.cpp", "JSRF/Event/Action.cpp", "JSRF/Menu/CTitleScreen.cpp",
                           "JSRF/Stage/CSysTagManager.cpp", "JSRF/Input/Rumble.cpp", "JSRF/Files/CPlayDemo.cpp",
                           # Il player originale esegue a 60 Hz: conservare anche la sua logica audio
                           # invece di introdurre stato tick e suoni seguiti del port desktop.
                           "JSRF/Sound/PlayerSounds.cpp"))
BOOTSTRAP = ("JSRF/Jet2.cpp", "JSRF/Musashi.cpp", "JSRF/Event/ActMan.cpp", "JSRF/Event/Action.cpp", "JSRF/Menu/CTitleScreen.cpp")
NATIVE_DATA = ("JSRF/Files/FileManager.cpp", "JSRF/Files/FileTypeReaders.cpp",
               "JSRF/Core/CTextureSlots.cpp", "JSRF/Files/WideFiles.cpp",
               "JSRF/Files/MapStageLoaders.cpp", "JSRF/Files/PlayerFileLoaders.cpp",
               "JSRF/Files/StageBin.cpp", "JSRF/Stage/CSysTagManager.cpp",
               "JSRF/Files/TitleFiles.cpp", "JSRF/Files/CPlayDemo.cpp",
               "JSRF/Files/CacheCarEndingFiles.cpp", "JSRF/Files/CCacheBuilder.cpp",
               "JSRF/Files/FontGarageFiles.cpp", "JSRF/Files/IconAndSprNormLoaders.cpp",
               "JSRF/Mission/CModel.cpp", "JSRF/Files/SaveData.cpp", "JSRF/Stage/StageObjectHelpers.cpp",
               "JSRF/Files/EffectAndStageObjFiles.cpp", "JSRF/Files/PeopleFiles.cpp",
               # Provider del giocatore originale e del runtime MUSASHI:
               # layout e puntatori a 32 bit, nessun servizio fittizio.
               "JSRF/Player/PlayerHelpers.cpp",
               "MUSASHI/AsyncFile.cpp", "MUSASHI/CAlertableThread.cpp",
               "MUSASHI/CMFile2.cpp", "MUSASHI/CPositionNotifier.cpp",
               "MUSASHI/Thread.cpp", "MUSASHI/ThreadEntryPoints.cpp", "MUSASHI/ThreadFactory.cpp") + PPC_NATIVE_ONLY + FINAL_PPC_ONLY
LEGACY_DECLARATIONS = ("xtl_d3d8.h", "xtl_dsound.h", "xgraphics.h")
SUFFIXES = {".c", ".cpp", ".h", ".hpp", ".inl", ".inc", ".asm"}
# Lista positiva: solo queste unità sono ammesse al primo target.
CORE = ("JSRF/Core/FRNG.cpp", "JSRF/Mission/KeyNames.cpp",
        "JSRF/Hud/HudLayout.cpp", "JSRF/Sound/CharacterSoundTables.cpp",
        "JSRF/Stage/GraphSearch.cpp",
        "JSRF/Stage/CSysBoxRegionManager.cpp",
        "JSRF/Stage/CSysChallengeRegionManager.cpp",
        "JSRF/Stage/CSysRouteSectionManager.cpp",
        "JSRF/Stage/ExitNameRegionManager.cpp",
        "JSRF/Stage/PlaneRegionManager.cpp",
        "JSRF/Hud/ScoreLabels.cpp",
        "JSRF/Files/CFileLoader.cpp",
        "JSRF/Files/ProgressFileLoaders.cpp",
        "JSRF/Core/AnimationMachine.cpp",
        "JSRF/Mission/MissionMap.cpp",
        "JSRF/Mission/MissionPlayerState.cpp",
        "JSRF/Mission/RacePathManager.cpp",
        "JSRF/Player/PlayerParams.cpp",
        "JSRF/Core/GameHelpers.cpp",
        "JSRF/Core/KeyframeAnimation.cpp",
        "JSRF/Event/ActSequence.cpp",
        "JSRF/Event/CFadeManager.cpp",
        "JSRF/Event/SetActionDelete.cpp",
        "JSRF/Files/FileManagerPlayerGet.cpp",
        "JSRF/Files/LogoFiles.cpp",
        "JSRF/Files/MarkTexFiles.cpp",
        "JSRF/Menu/CTitleScreenHost.cpp",
        "JSRF/Menu/GridLabel.cpp",
        "JSRF/Menu/CMarquee.cpp",
        "JSRF/Menu/PauseScreenTables.cpp",
        "JSRF/Actor/CPeopleWalker.cpp",
        "MUSASHI/InputStateTables.cpp",
        "JSRF/data_0022FCE0.cpp",
        "JSRF/data_00231D40.cpp",
        "JSRF/Effect/ModelShaders.cpp",
        "JSRF/Input/PadHost.cpp",
        "JSRF/Stage/CPointRegistry.cpp",
        "JSRF/Stage/CSysColiManager.cpp",
        "JSRF/Effect/CLightingAction.cpp",
        "JSRF/Mission/CProgressObject.cpp",
        "JSRF/Mission/TalkTriggers.cpp",
        "JSRF/Stage/CSysDeathWarpManager.cpp",
        "JSRF/Event/CSysCameraRegionManager.cpp",
        "JSRF/Hud/Timer.cpp",
        "JSRF/Mission/ModelMeshDraw.cpp",
        "JSRF/Actor/CSysPortalManager.cpp",
        "JSRF/Actor/CSysTeleporterManager.cpp",
        "JSRF/Input/Rumble.cpp",
        "JSRF/data_0020C750.cpp",
        "JSRF/data_001F97A8.cpp",
        "JSRF/Effect/LightStack.cpp",
        "JSRF/Core/CBatchBuffer.cpp",
        "JSRF/Core/ClothGrid.cpp",
        "JSRF/Menu/BestScoreRow.cpp",
        "JSRF/Menu/CBlastPointList.cpp",
        "JSRF/Menu/CCharacterIcon.cpp",
        "JSRF/Menu/CChoiceBox.cpp",
        "JSRF/Menu/CEndingScene.cpp",
        "JSRF/Menu/CFullScreenView.cpp",
        "JSRF/Menu/CMissionEndLabel.cpp",
        "JSRF/Menu/CMissionEndMenu.cpp",
        "JSRF/Menu/CRankRoulette.cpp",
        "JSRF/Menu/CStageGoalsPage.cpp",
        "JSRF/Menu/CSystemPage.cpp",
        "JSRF/Menu/CUncoveredPauseMenu.cpp",
        "JSRF/Menu/CVersusCamera.cpp",
        "JSRF/Menu/CVersusTagCamera.cpp",
        "JSRF/Menu/CharacterPortraits.cpp",
        "JSRF/Menu/MainPage.cpp",
        "JSRF/Menu/PauseMap.cpp",
        "JSRF/Menu/RoboyMenuFullPause.cpp",
        "JSRF/Menu/SaveConfirmMenu.cpp",
        "JSRF/Menu/SaveMediaMenu.cpp",
        "JSRF/Menu/SaveSlots.cpp",
        "JSRF/Menu/ScreenBars.cpp",
        "JSRF/Menu/SongTitles.cpp",
        "JSRF/Menu/TestRunPage.cpp",
        "JSRF/Menu/TutorialPage.cpp",
        "JSRF/Menu/VersusMenu.cpp",
        "JSRF/Menu/VersusTagSaves.cpp",
        "JSRF/Menu/VersusTagSelectStart.cpp",
        "JSRF/Menu/VersusTagSelectSteps.cpp",
        "JSRF/Mission/CGizaModel.cpp",
        "JSRF/Mission/CLapMarkers.cpp",
        "JSRF/Mission/CLayeredModel.cpp",
        "JSRF/Mission/CMissionGeometry.cpp",
        "JSRF/Mission/CMissionWindow.cpp",
        "JSRF/Mission/CPaintModel.cpp",
        "JSRF/Mission/CRaceMarkers.cpp",
        "JSRF/Actor/ArmKaijinStates.cpp",
        "JSRF/Actor/BenzAnimation.cpp",
        "JSRF/Actor/BenzSlots.cpp",
        "JSRF/Actor/CAkumu.cpp",
        "JSRF/Actor/CArmKaijin.cpp",
        "JSRF/Actor/CArmed.cpp",
        "JSRF/Actor/CBenz.cpp",
        "JSRF/Actor/CBouncingStageObjects.cpp",
        "JSRF/Actor/CCarGroup.cpp",
        "JSRF/Actor/CExpandingBlast.cpp",
        "JSRF/Actor/CFireKaijin.cpp",
        "JSRF/Actor/CFlameJet.cpp",
        "JSRF/Actor/CHarrier.cpp",
        "JSRF/Actor/CHayashi.cpp",
        "JSRF/Actor/CHeli.cpp",
        "JSRF/Actor/CHomingTrail.cpp",
        "JSRF/Actor/CKeikan.cpp",
        "JSRF/Actor/CKeikan2.cpp",
        "JSRF/Actor/CKigurumi.cpp",
        "JSRF/Actor/CKnockableObject.cpp",
        "JSRF/Actor/CMissionObject.cpp",
        "JSRF/Actor/CPatcar.cpp",
        "JSRF/Actor/CPeople.cpp",
        "JSRF/Actor/CPeopleBird.cpp",
        "JSRF/Actor/CPlacedEnemy.cpp",
        "JSRF/Actor/CPlacedKigurumi.cpp",
        "JSRF/Actor/CPointWalker.cpp",
        "JSRF/Actor/CProjectile.cpp",
        "JSRF/Actor/CRibbon.cpp",
        "JSRF/Actor/CRouteWalker.cpp",
        "JSRF/Actor/CSearchLight.cpp",
        "JSRF/Actor/CSpreadingFire.cpp",
        "JSRF/Actor/CSquadEnemy.cpp",
        "JSRF/Actor/CStageCarObject.cpp",
        "JSRF/Actor/CSwingDoors.cpp",
        "JSRF/Actor/CTank.cpp",
        "JSRF/Actor/CTrackCar.cpp",
        "JSRF/Actor/CTrain.cpp",
        "JSRF/Actor/CTrainMachine.cpp",
        "JSRF/Actor/CZako.cpp",
        "JSRF/Actor/FireKaijinAnimation.cpp",
        "JSRF/Actor/FlameJetExec.cpp",
        "JSRF/Actor/HarrierSlots.cpp",
        "JSRF/Actor/HayashiAnimations.cpp",
        "JSRF/Actor/HeliAnimation.cpp",
        "JSRF/Actor/HeliStates.cpp",
        "JSRF/Actor/LightBeams.cpp",
        "JSRF/Actor/Missile.cpp",
        "JSRF/Actor/PatcarBlend.cpp",
        "JSRF/Actor/PatcarSlots.cpp",
        "JSRF/Actor/PlacedEnemyAnimations.cpp",
        "JSRF/Actor/Shot.cpp",
        "JSRF/Actor/SpreadingFireExec.cpp",
        "JSRF/Actor/SquadEnemyMotion.cpp",
        "JSRF/Actor/TankPose.cpp",
        "JSRF/Actor/TrackCarGroup.cpp") + PLAY_ORIGINAL + FINAL_GAME_CORE
# Candidati del prossimo gruppo: ciascuno viene compilato indipendentemente da audit_batch.py.
BATCH = (
    "JSRF/Stage/CSysBoxRegionManager.cpp",
    "JSRF/Stage/CSysChallengeRegionManager.cpp",
    "JSRF/Stage/CSysRouteSectionManager.cpp",
    "JSRF/Stage/ExitNameRegionManager.cpp",
    "JSRF/Stage/PlaneRegionManager.cpp",
    "JSRF/Files/CFileLoader.cpp",
    "JSRF/Files/FileTypeReaders.cpp",
    "JSRF/Files/ProgressFileLoaders.cpp",
    "JSRF/Files/SaveData.cpp",
    "JSRF/Core/CLastStage.cpp",
    "JSRF/Core/GameHelpers.cpp",
    "JSRF/Core/AnimationMachine.cpp",
    "JSRF/Core/KeyframeAnimation.cpp",
    "JSRF/Mission/MissionClock.cpp",
    "JSRF/Mission/MissionMachine.cpp",
    "JSRF/Mission/MissionMap.cpp",
    "JSRF/Mission/MissionPlayerState.cpp",
    "JSRF/Mission/RacePathManager.cpp",
    "JSRF/Mission/NoiseTankGroup.cpp",
    "JSRF/Hud/ScoreLabels.cpp",
    "JSRF/Hud/TrickName.cpp",
    "JSRF/Player/PlayerParams.cpp",
    "JSRF/Player/HalfpipeSkateState.cpp",
    "MUSASHI/InputStateTables.cpp",
    "MUSASHI/MatrixAngles.cpp",
    "JSRF/Event/ActMan.cpp",
    "JSRF/Event/ActSequence.cpp",
    "JSRF/Event/Action.cpp",
    "JSRF/Event/Event.cpp",
    "JSRF/Event/FadeManagerExec.cpp",
    "JSRF/Event/CFadeManager.cpp",
    "JSRF/Event/SetActionDelete.cpp",
    "JSRF/Files/FileManager.cpp",
    "JSRF/Files/FileManagerEnemies.cpp",
    "JSRF/Files/FileManagerPlayerGet.cpp",
    "JSRF/Files/LogoFiles.cpp",
    "JSRF/Files/MarkDefaultFiles.cpp",
    "JSRF/Files/MarkTexFiles.cpp",
    "JSRF/Menu/CLogoScreen.cpp",
    "JSRF/Menu/CTitleScreen.cpp",
    "JSRF/Menu/CTitleScreenHost.cpp",
    "JSRF/Menu/CharacterGridMenu.cpp",
    "JSRF/Menu/GridCursor.cpp",
    "JSRF/Menu/GridLabel.cpp",
    "JSRF/Menu/CMarquee.cpp",
    "JSRF/Menu/PauseScreen.cpp",
    "JSRF/Menu/PauseScreenTables.cpp",
    "JSRF/Actor/CPeopleList.cpp",
    "JSRF/Actor/CPeopleWalker.cpp",
    "JSRF/Actor/ChainAttack.cpp",
)
CLOSURE = (
    "JSRF/data_0022FCE0.cpp",
    "JSRF/data_00231D40.cpp",
    "JSRF/Core/CTextureSlots.cpp",
    "JSRF/Effect/ModelShaders.cpp",
    "JSRF/Input/PadHost.cpp",
    "JSRF/Input/Rumble.cpp",
    "JSRF/Stage/CPointRegistry.cpp",
    "JSRF/Stage/CSysTagManager.cpp",
    "JSRF/Stage/CSysColiManager.cpp",
    "JSRF/Effect/CLightingAction.cpp",
    "JSRF/Mission/CProgressObject.cpp",
    "JSRF/Mission/TalkTriggers.cpp",
    "JSRF/Stage/CSysDeathWarpManager.cpp",
    "JSRF/Event/CSysCameraRegionManager.cpp",
    "JSRF/Hud/Timer.cpp",
    "JSRF/Mission/CModel.cpp",
    "JSRF/Sound/CTrtADXStreamManagerXbox.cpp",
    "JSRF/Sound/SoundBankPlay.cpp",
    "JSRF/Mission/ModelMeshDraw.cpp",
    "JSRF/Actor/CSysPortalManager.cpp",
    "JSRF/Actor/CSysTeleporterManager.cpp",
    "MUSASHI/MMatrix.cpp",
    "MUSASHI/MMath.cpp",
    "MUSASHI/CollisionPlane.cpp",
    "MUSASHI/MatrixStack.cpp",
    "MUSASHI/MatrixQuaternions.cpp",
    "MUSASHI/LinearCurve.cpp",
    "JSRF/data_0020C750.cpp",
    "JSRF/data_001F97A8.cpp",
    "JSRF/Effect/LightStack.cpp",
)
MENU_BATCH = (
    "JSRF/Core/CBatchBuffer.cpp",
    "JSRF/Core/ClothGrid.cpp",
    "JSRF/Core/TickRate.cpp",
    "JSRF/Event/CEventCamera.cpp",
    "JSRF/Event/CEventPlayer.cpp",
    "JSRF/Event/HostGlue.cpp",
    "JSRF/Event/PlayerCamera.cpp",
    "JSRF/Event/PlayerCameraModes.cpp",
    "JSRF/Files/CFlagList.cpp",
    "JSRF/Files/EffectAndStageObjFiles.cpp",
    "JSRF/Files/EffectModels.cpp",
    "JSRF/Files/EffectTables.cpp",
    "JSRF/Files/Europe.cpp",
    "JSRF/Files/EventFiles.cpp",
    "JSRF/Files/MotionFile.cpp",
    "JSRF/Files/PeopleFiles.cpp",
    "JSRF/Files/TalkEventFiles.cpp",
    "JSRF/Files/WideDemo.cpp",
    "JSRF/Files/WideMission.cpp",
    "JSRF/Files/WidePeople.cpp",
    "JSRF/Files/WideStage.cpp",
    "JSRF/Menu/BestScoreRow.cpp",
    "JSRF/Menu/CBlastPointList.cpp",
    "JSRF/Menu/CCharacterIcon.cpp",
    "JSRF/Menu/CCharacterSelectOverlay.cpp",
    "JSRF/Menu/CChoiceBox.cpp",
    "JSRF/Menu/CCityMap.cpp",
    "JSRF/Menu/CClearScreen.cpp",
    "JSRF/Menu/CCopSpawnView.cpp",
    "JSRF/Menu/CEndingPictures.cpp",
    "JSRF/Menu/CEndingScene.cpp",
    "JSRF/Menu/CFullScreenView.cpp",
    "JSRF/Menu/CItemPicture.cpp",
    "JSRF/Menu/CMissionEndLabel.cpp",
    "JSRF/Menu/CMissionEndMenu.cpp",
    "JSRF/Menu/CRankRoulette.cpp",
    "JSRF/Menu/CSaveMenu.cpp",
    "JSRF/Menu/CStageGoalsPage.cpp",
    "JSRF/Menu/CSystemPage.cpp",
    "JSRF/Menu/CUncoveredPauseMenu.cpp",
    "JSRF/Menu/CVersusCamera.cpp",
    "JSRF/Menu/CVersusTagCamera.cpp",
    "JSRF/Menu/CharacterPortraits.cpp",
    "JSRF/Menu/GarageMusicPage.cpp",
    "JSRF/Menu/MainPage.cpp",
    "JSRF/Menu/MenuKeys.cpp",
    "JSRF/Menu/MissionStartWindow.cpp",
    "JSRF/Menu/NetLobby.cpp",
    "JSRF/Menu/OptionsPage.cpp",
    "JSRF/Menu/PauseMap.cpp",
    "JSRF/Menu/PauseMapItems.cpp",
    "JSRF/Menu/PauseSettings.cpp",
    "JSRF/Menu/RoboyMenuFull.cpp",
    "JSRF/Menu/RoboyMenuFullPause.cpp",
    "JSRF/Menu/SaveConfirmMenu.cpp",
    "JSRF/Menu/SaveMediaMenu.cpp",
    "JSRF/Menu/SaveMenu.cpp",
    "JSRF/Menu/SaveSlots.cpp",
    "JSRF/Menu/ScreenBars.cpp",
    "JSRF/Menu/SongTitles.cpp",
    "JSRF/Menu/TestRunPage.cpp",
    "JSRF/Menu/TutorialPage.cpp",
    "JSRF/Menu/VersusMenu.cpp",
    "JSRF/Menu/VersusModeSelect.cpp",
    "JSRF/Menu/VersusTagDraw.cpp",
    "JSRF/Menu/VersusTagSaves.cpp",
    "JSRF/Menu/VersusTagSelectStart.cpp",
    "JSRF/Menu/VersusTagSelectSteps.cpp",
    "JSRF/Mission/CGizaModel.cpp",
    "JSRF/Mission/CLapMarkers.cpp",
    "JSRF/Mission/CLayeredModel.cpp",
    "JSRF/Mission/CMission.cpp",
    "JSRF/Mission/CMissionGeometry.cpp",
    "JSRF/Mission/CMissionWindow.cpp",
    "JSRF/Mission/CNoiseTank.cpp",
    "JSRF/Mission/CPaintModel.cpp",
    "JSRF/Mission/CRaceMarkers.cpp",
    "JSRF/Mission/CTalkEvent.cpp",
    "JSRF/Mission/Countdown.cpp",
    "JSRF/Mission/MissionObjectManager.cpp",
)
ACTOR_BATCH = (
    "JSRF/Actor/ArmKaijinStates.cpp",
    "JSRF/Actor/Ball.cpp",
    "JSRF/Actor/BenzAnimation.cpp",
    "JSRF/Actor/BenzSlots.cpp",
    "JSRF/Actor/CAkumu.cpp",
    "JSRF/Actor/CArmKaijin.cpp",
    "JSRF/Actor/CArmed.cpp",
    "JSRF/Actor/CBenz.cpp",
    "JSRF/Actor/CBouncingStageObjects.cpp",
    "JSRF/Actor/CCarGroup.cpp",
    "JSRF/Actor/CExpandingBlast.cpp",
    "JSRF/Actor/CFireKaijin.cpp",
    "JSRF/Actor/CFlameJet.cpp",
    "JSRF/Actor/CHarrier.cpp",
    "JSRF/Actor/CHayashi.cpp",
    "JSRF/Actor/CHeli.cpp",
    "JSRF/Actor/CHomingTrail.cpp",
    "JSRF/Actor/CKeikan.cpp",
    "JSRF/Actor/CKeikan2.cpp",
    "JSRF/Actor/CKigurumi.cpp",
    "JSRF/Actor/CKnockableObject.cpp",
    "JSRF/Actor/CMissionObject.cpp",
    "JSRF/Actor/CPatcar.cpp",
    "JSRF/Actor/CPeople.cpp",
    "JSRF/Actor/CPeopleBird.cpp",
    "JSRF/Actor/CPlacedEnemy.cpp",
    "JSRF/Actor/CPlacedKigurumi.cpp",
    "JSRF/Actor/CPointWalker.cpp",
    "JSRF/Actor/CProjectile.cpp",
    "JSRF/Actor/CRibbon.cpp",
    "JSRF/Actor/CRouteWalker.cpp",
    "JSRF/Actor/CSearchLight.cpp",
    "JSRF/Actor/CSpreadingFire.cpp",
    "JSRF/Actor/CSquadEnemy.cpp",
    "JSRF/Actor/CStageCarObject.cpp",
    "JSRF/Actor/CSwingDoors.cpp",
    "JSRF/Actor/CSysPortalManager.cpp",
    "JSRF/Actor/CSysTeleporterManager.cpp",
    "JSRF/Actor/CTank.cpp",
    "JSRF/Actor/CTrackCar.cpp",
    "JSRF/Actor/CTrain.cpp",
    "JSRF/Actor/CTrainMachine.cpp",
    "JSRF/Actor/CZako.cpp",
    "JSRF/Actor/FireKaijinAnimation.cpp",
    "JSRF/Actor/FlameJetExec.cpp",
    "JSRF/Actor/HarrierSlots.cpp",
    "JSRF/Actor/HayashiAnimations.cpp",
    "JSRF/Actor/HeliAnimation.cpp",
    "JSRF/Actor/HeliStates.cpp",
    "JSRF/Actor/LightBeams.cpp",
    "JSRF/Actor/Missile.cpp",
    "JSRF/Actor/PatcarBlend.cpp",
    "JSRF/Actor/PatcarSlots.cpp",
    "JSRF/Actor/PlacedEnemyAnimations.cpp",
    "JSRF/Actor/Shot.cpp",
    "JSRF/Actor/SpreadingFireExec.cpp",
    "JSRF/Actor/SquadEnemyMotion.cpp",
    "JSRF/Actor/TankPose.cpp",
    "JSRF/Actor/ThrownPickup.cpp",
    "JSRF/Actor/TrackCarGroup.cpp",
)
PATTERNS = {
    "x86": r"(?i)\b(?:__asm|_asm|__m128\w*|_mm_\w+|__rdtsc)\b",
    "msvc": r"\b(?:__fastcall|__stdcall|__declspec|__ptr32|__int64)\b",
    "host-api": r"(?i)\b(?:SDL_\w+|Vk\w+|Windows\.h|D3D\w+|DirectSound\w+)\b",
    "desktop-pointer-shim": r"\b(?:P32P|PPCAST|OUTP|P32_SIZE|INLINE_EMITTED)\b",
}

def inventory(repo, native_endian=False, native_renderer=False):
    original = repo / "Jet2Decomp" / "src"
    overlay = repo / "src"
    if not (original / "JSRF" / "Core" / "FRNG.cpp").is_file() or not overlay.is_dir():
        raise ValueError("Inizializzare Jet2Decomp e utilizzare la radice Jet2")
    # Riusiamo esclusivamente il sostitutore asm originale, senza wide.py x64.
    spec = importlib.util.spec_from_file_location("jet2_desktop_build", repo / "build.py")
    desktop = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(desktop)
    endian = None
    native_save = None
    native_async = None
    native_audio = None
    boot_font = None
    lifecycle = None
    texture_slots = None
    render_flow = None
    dyn_texel = None
    xgraphics = None
    if native_renderer:
        flow_path=repo / "ports/xbox360/game_build/native32_render_flow.py"
        dynamic_path=repo / "ports/xbox360/game_build/native32_dynamic_texel.py"
        xgraphics_path=repo / "ports/xbox360/game_build/native32_xgraphics.py"
        for helper_path,key in ((dynamic_path,"dynamic"),(xgraphics_path,"xgraphics")):
            if helper_path.is_file():
                spec_extra=importlib.util.spec_from_file_location("jet2_native_"+key,helper_path)
                extra_mod=importlib.util.module_from_spec(spec_extra)
                spec_extra.loader.exec_module(extra_mod)
                if key=="dynamic": dyn_texel=extra_mod
                else: xgraphics=extra_mod
        if flow_path.is_file():
            flow_spec=importlib.util.spec_from_file_location("jet2_native_render_flow",flow_path)
            render_flow=importlib.util.module_from_spec(flow_spec)
            flow_spec.loader.exec_module(render_flow)
    if native_endian:
        endian_path = repo / "ports/xbox360/native32_endian.py"
        if not endian_path.is_file():
            raise ValueError("Integrare prima il modulo native32_endian del port")
        endian_spec = importlib.util.spec_from_file_location("jet2_native_endian", endian_path)
        endian = importlib.util.module_from_spec(endian_spec)
        endian_spec.loader.exec_module(endian)
        lifecycle_path=repo / "ports/xbox360/game_build/native32_lifecycle.py"
        slot_path=repo / "ports/xbox360/game_build/native32_texture_slots.py"
        if lifecycle_path.is_file():
            spec_life=importlib.util.spec_from_file_location("jet2_native_lifecycle",lifecycle_path)
            lifecycle=importlib.util.module_from_spec(spec_life)
            spec_life.loader.exec_module(lifecycle)
        if slot_path.is_file():
            spec_slots=importlib.util.spec_from_file_location("jet2_native_texture_slots",slot_path)
            texture_slots=importlib.util.module_from_spec(spec_slots)
            spec_slots.loader.exec_module(texture_slots)
        save_path=repo / "ports/xbox360/game_build/native32_save.py"
        async_path=repo / "ports/xbox360/game_build/native32_async.py"
        boot_path=repo / "ports/xbox360/game_build/native32_boot.py"
        if boot_path.is_file():
            spec_boot=importlib.util.spec_from_file_location("jet2_native_boot",boot_path)
            boot_font=importlib.util.module_from_spec(spec_boot)
            spec_boot.loader.exec_module(boot_font)
        audio_path=repo / "ports/xbox360/game_build/native32_audio.py"
        if audio_path.is_file():
            audio_spec=importlib.util.spec_from_file_location("jet2_native_audio",audio_path)
            native_audio=importlib.util.module_from_spec(audio_spec)
            audio_spec.loader.exec_module(native_audio)
        if async_path.is_file():
            async_spec=importlib.util.spec_from_file_location("jet2_native_async",async_path)
            native_async=importlib.util.module_from_spec(async_spec)
            async_spec.loader.exec_module(native_async)
        if save_path.is_file():
            save_spec=importlib.util.spec_from_file_location("jet2_native_save",save_path)
            native_save=importlib.util.module_from_spec(save_spec)
            save_spec.loader.exec_module(native_save)
    records, sources = {}, {}
    for origin, base in (("submodule", original), ("overlay", overlay)):
        for path in sorted(base.rglob("*")):
            if path.is_symlink() or not path.is_file() or path.suffix not in SUFFIXES:
                continue
            rel = path.relative_to(base).as_posix()
            if origin == "overlay" and rel in NATIVE_REVERT:
                continue
            # Selezionare prima di trasformare: il raw che sarà sostituito non
            # deve soddisfare gli anchor specifici dell'overlay effettivo.
            replacement=overlay/rel
            if (origin == "submodule" and rel not in NATIVE_REVERT and
                    replacement.is_file() and not replacement.is_symlink()):
                continue
            raw = path.read_bytes()
            data = endian.apply_native32_endian(rel, raw, repo) if endian else raw
            if native_save:
                data=native_save.apply_native32_save(rel,data,repo)
            data = apply_header_fixups(rel, data)
            data = apply_unit_fixups(rel, data, desktop.replace_asm_functions, desktop.functions)
            data = apply_core_fixups(rel, data)
            if lifecycle:
                data=lifecycle.apply_lifecycle_fixups(rel,data)
            if native_audio:
                data=native_audio.apply_audio_fixups(rel,data)
            if native_async:
                data=native_async.apply_async_fixups(rel,data)
            if render_flow and rel in ("JSRF/Event/Action.cpp","JSRF/Event/ActMan.cpp","JSRF/Menu/CLogoScreen.cpp"):
                data=render_flow.apply_render_flow_fixups(rel,data.decode("latin1")).encode("latin1")
            if dyn_texel and rel in ("MUSASHI/MGameGL.cpp","MUSASHI/GraphicsInitialize.cpp","JSRF/Graffiti/GraffitiTagSave.cpp","JSRF/Graffiti/GraffitiMenuPictures.cpp"):
                data=dyn_texel.apply_dynamic_texel_fixups(rel,data.decode("latin1"),desktop.functions).encode("latin1")
            if xgraphics and rel in ("XDK/XGraphics/s3_intrf.cpp","XDK/XGraphics/s3_quant.cpp"):
                data=xgraphics.apply_xgraphics_fixups(rel,data.decode("latin1")).encode("latin1")
            if boot_font:
                data=boot_font.apply_boot_fixups(rel,data)
            if texture_slots and native_renderer:
                value=data.decode("latin1")
                if rel=="JSRF/Core/CTextureSlots.cpp":
                    value=texture_slots.apply_texture_slot_fixups(rel,value,desktop.functions)
                value=texture_slots.apply_texture_consumer_fixups(rel,value)
                value=texture_slots.apply_texture_resource_fixups(rel,value)
                data=value.encode("latin1")
            # L'overlay moderno ha precedenza come nel build desktop; nessun widening x64.
            tags = sorted(key for key, pattern in PATTERNS.items()
                          if re.search(pattern, data.decode("latin1")))
            unit = path.suffix in (".c", ".cpp") and rel.startswith(UNITS)
            role = "bootstrap" if rel in BOOTSTRAP else "native-data" if native_endian and rel in NATIVE_DATA else "core" if rel in CORE else "batch-audit" if rel in BATCH else "closure-audit" if rel in CLOSURE else "menu-audit" if rel in MENU_BATCH else "actor-audit" if rel in ACTOR_BATCH else "play-audit" if rel in PLAY_BATCH else "audit-unit" if unit else "support"
            if origin == "overlay":
                tags.append("desktop-overlay")
            records[rel] = dict(path=rel, role=role, origin=origin, tags=tags,
                                sha256=hashlib.sha256(data).hexdigest(),
                                input_sha256=hashlib.sha256(raw).hexdigest(), patched=(data != raw),
                                replaces_original=(origin == "overlay" and (original/rel).is_file()), reverted_overlay=(rel in NATIVE_REVERT and (overlay/rel).is_file()))
            sources[rel] = data
    if native_renderer:
        alias_path = repo / "ports/xbox360/game_build/native32_render_aliases.py"
        if not alias_path.is_file():
            raise ValueError("Integrare prima il generatore degli alias renderer nativi")
        alias_spec = importlib.util.spec_from_file_location("jet2_render_aliases", alias_path)
        alias_mod = importlib.util.module_from_spec(alias_spec)
        alias_spec.loader.exec_module(alias_mod)
        rel="MUSASHI/NativeRendererAliases.cpp"
        data=alias_mod.generate_render_aliases(repo, desktop.functions)
        records[rel]=dict(path=rel, role="native-renderer", origin="generated-alias", tags=[],
                          sha256=hashlib.sha256(data).hexdigest(), input_sha256=None,
                          patched=True, replaces_original=False, reverted_overlay=False)
        sources[rel]=data
    game_aliases = []
    if native_endian and native_renderer:
        alias_path=repo / "ports/xbox360/game_build/native32_game_aliases.py"
        if not alias_path.is_file():
            raise ValueError("Integrare prima gli alias del gioco/factory")
        spec_game=importlib.util.spec_from_file_location("jet2_game_aliases",alias_path)
        game_mod=importlib.util.module_from_spec(spec_game)
        spec_game.loader.exec_module(game_mod)
        for rel,data in sorted(game_mod.generate_game_aliases(repo,desktop.functions,sources).items()):
            records[rel]=dict(path=rel,role="native-data",origin="generated-alias",tags=[],
                              sha256=hashlib.sha256(data).hexdigest(),input_sha256=None,
                              patched=True,replaces_original=False,reverted_overlay=False)
            sources[rel]=data
            game_aliases.append(rel)
    for rel in set(CORE + BATCH + BOOTSTRAP + CLOSURE + MENU_BATCH + ACTOR_BATCH + PLAY_BATCH + (NATIVE_DATA if native_endian else ())):
        if rel not in records or (rel in CORE and records[rel]["origin"] != "submodule"):
            raise ValueError("Unità selezionata assente o sostituita: riesaminare " + rel)
    result = {"schema": 9, "native_save": native_save is not None, "native_async": native_async is not None, "native_audio": native_audio is not None, "native_boot_font": boot_font is not None, "native_render_flow": render_flow is not None, "native_dynamic_texel": dyn_texel is not None, "native_xgraphics": xgraphics is not None, "native_renderer": native_renderer, "native_endian": native_endian, "native_data": (list(NATIVE_DATA) + game_aliases) if native_endian else [], "native_game_aliases": game_aliases, "bootstrap": list(BOOTSTRAP), "closure": list(CLOSURE), "menu_batch": list(MENU_BATCH), "actor_batch": list(ACTOR_BATCH), "play_batch": list(PLAY_BATCH), "legacy_headers": {name: hashlib.sha256((repo / "x64/include" / name).read_bytes()).hexdigest() for name in LEGACY_DECLARATIONS}, "profile": "native32-candidate",
              "candidate_batch": list(BATCH), "files": [records[k] for k in sorted(records)]}
    result["counts"] = dict(sorted(Counter(r["role"] for r in records.values()).items()))
    return result, sources

def serialize(manifest):
    return json.dumps(manifest, indent=2, sort_keys=True) + "\n"

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--native-endian", action="store_true", help="Applica il modulo BE nativo verificato")
    parser.add_argument("--native-renderer", action="store_true", help="Genera alias renderer provati dal binario originale")
    output = parser.add_mutually_exclusive_group(required=True)
    output.add_argument("--output", type=Path, help="Nuova cartella, esterna ai sorgenti")
    output.add_argument("--manifest-only", action="store_true")
    args = parser.parse_args()
    repo = args.repo.resolve()
    manifest, sources = inventory(repo, args.native_endian,args.native_renderer)
    if args.manifest_only:
        print(serialize(manifest), end="")
        return
    dst = args.output.resolve()
    # Nessuna cancellazione; evitare ogni scrittura su una sorgente o checkout.
    forbidden = [repo / "src", repo / "Jet2Decomp", repo / "host", repo / "x64", repo / ".git"]
    if dst == repo or dst in repo.parents or any(dst == p or p in dst.parents for p in forbidden):
        raise ValueError("Destinazione non consentita")
    dst.mkdir(parents=True, exist_ok=False)
    for rel, data in sources.items():
        p = dst / "src" / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    legacy = dst / "compat/jet2_legacy"
    legacy.mkdir(parents=True)
    for name in LEGACY_DECLARATIONS:
        data = (repo / "x64/include" / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != manifest["legacy_headers"][name]:
            raise ValueError("Dichiarazioni legacy modificate durante preparazione")
        (legacy / name).write_bytes(data)
    (dst / "manifest.json").write_text(serialize(manifest), encoding="utf-8")
    # La lista CMake viene derivata dallo stesso inventario: niente doppia allowlist.
    core = [r["path"] for r in manifest["files"] if r["role"] == "core"]
    (dst / "core_sources.cmake").write_text(
        "set(JET2_CORE_SOURCES\n" + "".join('  "${SOURCE}/' + p + '"\n' for p in core) + ")\n", encoding="utf-8")
    bootstrap = [r["path"] for r in manifest["files"] if r["role"] == "bootstrap"]
    (dst / "bootstrap_sources.cmake").write_text(
        "set(JET2_BOOTSTRAP_SOURCES\n" + "".join('  "${SOURCE}/' + p + '"\n' for p in bootstrap) + ")\n", encoding="utf-8")
    native_data = [r["path"] for r in manifest["files"] if r["role"] == "native-data"]
    (dst / "native_data_sources.cmake").write_text(
        "set(JET2_NATIVE_DATA_SOURCES\n" + "".join('  "${SOURCE}/' + p + '"\n' for p in native_data) + ")\n", encoding="utf-8")
    print(manifest["counts"])

if __name__ == "__main__":
    main()

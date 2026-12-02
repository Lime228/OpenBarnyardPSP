#pragma once

#include <Toshi/Defines.h>

TBOOL APlaySSeqVO_PSP( TINT a_iSubstream );
TBOOL APlayVoiceStream_PSP( const TCHAR* a_szPath );
void AStopSSeqVO_PSP();
TINT AGetSSeqVOTime_PSP();
TUINT AGetSSeqVOUnderruns_PSP();

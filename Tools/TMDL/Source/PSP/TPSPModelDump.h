#pragma once

#include <Toshi/Defines.h>
#include <iosfwd>

namespace Toshi { class TSkeleton; }

void WritePSPModelSkeleton( std::ostream& a_rOutput, Toshi::TSkeleton& a_rSkeleton );
TBOOL ExportPSPModelDump( const TCHAR* a_pInputPath, const TCHAR* a_pOutputPath, const TCHAR* a_pModelName, TINT a_iLOD );

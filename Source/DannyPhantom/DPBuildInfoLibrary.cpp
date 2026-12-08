#include "DPBuildInfoLibrary.h"

FString UDPBuildInfoLibrary::GetDannyPhantomBuildInfo()
{
	return FString::Printf(TEXT("DannyPhantom C++ module, built %s %s"), ANSI_TO_TCHAR(__DATE__), ANSI_TO_TCHAR(__TIME__));
}

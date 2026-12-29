#include "RicocheyStrings.h"

#include "RicocheyUserSettings.h"

extern "C" const char* ferro_libelle(uint8,int32);
const TCHAR* FRicocheyStrings::Get(ERicocheyText t) {
    return Get(t,FRicocheyUserSettings::LanguageIndex);
}
const TCHAR* FRicocheyStrings::Get(ERicocheyText t,int32 langue) {
    return ferro_libelle(uint8(t),langue);
}

extern "C" const char* ferro_libelle_mode(uint8,bool,int32);
const TCHAR* FRicocheyStrings::ModeLabel(ERicocheyRunMode m) {
    return ferro_libelle_mode(uint8(m),false,FRicocheyUserSettings::LanguageIndex);
}
const TCHAR* FRicocheyStrings::ModeKicker(ERicocheyRunMode m) {
    return ferro_libelle_mode(uint8(m),true,FRicocheyUserSettings::LanguageIndex);
}

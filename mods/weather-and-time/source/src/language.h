#pragma once
#include <windows.h>
#include <cwchar>

namespace sky {
enum class Language { english, german };

constexpr Language selectLanguage(LSTATUS status,DWORD written) noexcept {
    return status==ERROR_SUCCESS&&written==4?Language::german:Language::english;
}
inline Language clientLanguage() noexcept {
    // DS2 stores text and speech separately. Only read the text preference.
    DWORD value{},length=sizeof(value);
    const auto status=RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\KOJIMA PRODUCTIONS\\DEATH STRANDING 2 - ON THE BEACH",
        L"WrittenLanguage",RRF_RT_REG_DWORD,nullptr,&value,&length);
    return selectLanguage(status,value);
}

struct Captions {
    Language language;
    constexpr const wchar_t* pick(const wchar_t* en,const wchar_t* de)const{
        return language==Language::german?de:en;
    }
    const wchar_t* planner=pick(L"Weather schedule",L"Wetter planen");
    const wchar_t* title=pick(L"Weather & Time",L"Wetter & Zeit");
    const wchar_t* close=pick(L"%s   Close",L"%s   Schließen");
    const wchar_t* inactive=pick(L"INACTIVE",L"INAKTIV");
    const wchar_t* localTime=pick(L"LOCAL TIME",L"ORTSZEIT");
    const wchar_t* region=pick(L"NEAR SAM   ·   REGION %02d",L"BEI SAM   ·   REGION %02d");
    const wchar_t* location=pick(L"NEAR SAM",L"BEI SAM");
    const wchar_t* btRain=pick(L"BT Timefall",L"BT-Regen");
    const wchar_t* sandstorm=pick(L"Sandstorm",L"Sandsturm");
    const wchar_t* watcher=pick(L"Watcher",L"Watcher");
    const wchar_t* aurora=pick(L"Aurora",L"Polarlicht");
    const wchar_t* noSignal=pick(L"No signal",L"Kein Signal");
    const wchar_t* timeOfDay=pick(L"TIME OF DAY",L"TAGESZEIT");
    const wchar_t* padMinutes=pick(L"15 min steps   /   Hold LB for 1 min",L"15 Min.   /   LB halten für 1 Min.");
    const wchar_t* keyMinutes=pick(L"15 min steps   /   Hold Shift for 1 min",L"15 Min.   /   Umschalt halten für 1 Min.");
    const wchar_t* preset=pick(L"Preset",L"Schnellwahl");
    const wchar_t* time=pick(L"Time",L"Uhrzeit");
    const wchar_t* set=pick(L"Set",L"Setzen");
    const wchar_t* chooseWeather=pick(L"WEATHER",L"WETTER WÄHLEN");
    const wchar_t* endsPlan=pick(L"Choosing weather stops the schedule",L"Einzelwahl beendet den Plan");
    const wchar_t* clickWeather=pick(L"Click to change the weather",L"Anklicken zum Wechseln");
    const wchar_t* padWeather=pick(L"Press A to change the weather",L"Mit A wechseln");
    const wchar_t* keyWeather=pick(L"Press Enter to change the weather",L"Mit Enter wechseln");
    const wchar_t* editPlan=pick(L"Edit schedule  ›",L"Plan bearbeiten  ›");
    const wchar_t* planWeather=pick(L"Schedule weather  ›",L"Wetter planen  ›");
    const wchar_t* stopPlan=pick(L"Stop schedule",L"Plan stoppen");
    const wchar_t* resetWeather=pick(L"Reset weather",L"Wetter zurücksetzen");
    const wchar_t* daily=pick(L"DAILY  ·  IN-GAME TIME",L"TÄGLICH  ·  SPIELUHR");
    const wchar_t* regionTime=pick(L"Region %02d    ·    Local time %02d:%02d",L"Region %02d    ·    Ortszeit %02d:%02d");
    const wchar_t* noTime=pick(L"Time unavailable",L"Keine Ortszeit");
    const wchar_t* customPlan=pick(L"Custom schedule",L"Eigener Plan");
    const wchar_t* shuffle=pick(L"Shuffle",L"Neu mischen");
    const wchar_t* startTime=pick(L"START TIME",L"AB UHRZEIT");
    const wchar_t* weather=pick(L"WEATHER",L"WETTER");
    const wchar_t* add=pick(L"+   Add time",L"+   Uhrzeit hinzufügen");
    const wchar_t* timeline=pick(L"DAILY FORECAST",L"TAGESVERLAUF");
    const wchar_t* plannedNow=pick(L"Scheduled now   ·   %s",L"Jetzt im Plan   ·   %s");
    const wchar_t* back=pick(L"‹  Back",L"‹  Zurück");
    const wchar_t* applyPlan=pick(L"Save changes",L"Plan übernehmen");
    const wchar_t* startPlan=pick(L"Start schedule",L"Plan starten");
    const wchar_t* suspended=pick(L"Last update shown  ·  Input paused",L"Letzter Stand  ·  Eingabe pausiert");
    const wchar_t* fault=pick(L"Game check failed. The mod has stopped.",L"Spielprüfung fehlgeschlagen. Mod angehalten.");
    const wchar_t* waiting=pick(L"Waiting for free roam with Sam …",L"Warte auf freies Spiel mit Sam …");
    const wchar_t* pending=pick(L"Checking selection …",L"Auswahl wird geprüft …");
    const wchar_t* changed=pick(L"Game state changed. Please try again.",L"Spielzustand geändert. Bitte erneut wählen.");
    const wchar_t* duplicate=pick(L"Use a different time for each entry.",L"Jede Uhrzeit darf nur einmal vorkommen.");
    const wchar_t* unavailable=pick(L"This option is currently unavailable.",L"Diese Auswahl ist gerade nicht verfügbar.");
    const wchar_t* planPaused=pick(L"Schedule paused. Weather changes are unavailable.",L"Plan pausiert · Wetterwechsel derzeit gesperrt.");
    const wchar_t* blocked=pick(L"Weather cannot be changed here right now.",L"Hier lässt sich das Wetter gerade nicht ändern.");
    const wchar_t* padDelete=pick(L"Hold LB for 1 min steps   ·   X removes this entry",L"LB halten für 1 Min.   ·   X löscht den Zeitpunkt");
    const wchar_t* keyDelete=pick(L"Hold Shift for 1 min steps   ·   Page Down removes entry",L"Umschalt für 1 Min.   ·   Bild ↓ löscht den Zeitpunkt");
    const wchar_t* templateHelp=pick(L"Templates set eight entries, three hours apart.",L"Vorlagen füllen acht Einträge im Abstand von drei Stunden.");
    const wchar_t* repeatHelp=pick(L"Each entry repeats daily and lasts until the next one.",L"Jeder Eintrag gilt täglich bis zur nächsten Uhrzeit.");
    const wchar_t* stopHelp=pick(L"Stop the schedule and restore the previous forecast.",L"Plan beenden und die vorige Wetterfolge laden.");
    const wchar_t* constant=pick(L"Schedule active   ·   %s",L"Tagesplan aktiv   ·   %s");
    const wchar_t* nextChange=pick(L"Schedule active   ·   %s    →    %02d:%02d  %s",L"Plan aktiv   ·   %s    →    %02d:%02d  %s");
    const wchar_t* clockSet=pick(L"Time updated.",L"Uhrzeit übernommen.");
    const wchar_t* planHelp=pick(L"Change the weather based on the in-game clock.",L"Wetter nach der Spieluhr wechseln lassen.");
    const wchar_t* restored=pick(L"Weather restored   ·   %s",L"Wetter zurückgesetzt   ·   %s");
    const wchar_t* confirmed=pick(L"%s   ·   Confirmed at Sam’s location",L"%s   ·   bei Sam bestätigt");
    const wchar_t* inProgress=pick(L"Switching to %s    ·    %llu s elapsed",L"Ziel   %s    ·    Wechsel läuft seit %llu s");
    const wchar_t* unconfirmed=pick(L"Target   %s    ·    Awaiting local confirmation",L"Ziel   %s    ·    bei Sam noch nicht bestätigt");
    const wchar_t* restoreHelp=pick(L"Restore the previous forecast for this region.",L"Die vorherige Wetterfolge dieser Region laden.");
    const wchar_t* nothingToRestore=pick(L"No weather changes to undo.",L"Keine eigene Änderung zum Zurücksetzen.");
    const wchar_t* mainHelp=pick(L"Choose the weather now or set a daily schedule.",L"Ein Wetter für alle 8 Abschnitte wählen oder planen.");
    const wchar_t* resume=pick(L"Switch back to DS2 to use the menu",L"Zum Bedienen zurück zu DS2 wechseln");
    const wchar_t* mouseEntry=pick(L"Scroll  Change time     Click  Change weather",L"Rad  Uhrzeit ändern     Klick  Wetter wechseln");
    const wchar_t* padEntry=pick(L"↑ ↓  Row      ← →  Time      A  Weather",L"↑ ↓  Zeile      ← →  Uhrzeit      A  Wetter");
    const wchar_t* keyEntry=pick(L"↑ ↓  Row      ← →  Time      Enter  Weather",L"↑ ↓  Zeile      ← →  Uhrzeit      Enter  Wetter");
    const wchar_t* customHelp=pick(L"← →  Template     ↓  Times     ↑  Start button",L"← →  Vorlage     ↓  Zeiten     ↑  Zum Start");
    const wchar_t* padTemplate=pick(L"← →  Template     A  Shuffle     B  Back",L"← →  Vorlage     A  Mischen     B  Zurück");
    const wchar_t* keyTemplate=pick(L"← →  Template     Enter  Shuffle     ↑  Start button",L"← →  Vorlage     Enter  Mischen     ↑  Zum Start");
    const wchar_t* padChoose=pick(L"↑ ↓  Row       A  Select       B  Back",L"↑ ↓  Zeile       A  Wählen       B  Zurück");
    const wchar_t* keyChoose=pick(L"↑ ↓  Row       Enter  Select       Backspace  Back",L"↑ ↓  Zeile       Enter  Wählen       Rücktaste  Zurück");
    const wchar_t* padMain=pick(L"D-pad / Stick      A  Select      B  Back",L"Steuerkreuz / Stick      A  Wählen      B  Zurück");
    const wchar_t* mouseMain=pick(L"Click  Select      Scroll  Change      Right-click  Back",L"Klick  Wählen      Rad  Ändern      Rechtsklick  Zurück");
    const wchar_t* keyMain=pick(L"↑ ↓  Row       ← →  Change       Enter  Apply",L"↑ ↓  Zeile       ← →  Auswahl       Enter  Übernehmen");
    const wchar_t* names[4]={
        pick(L"Sunny",L"Sonnig"),
        pick(L"Cloudy",L"Bewölkt"),
        pick(L"Timefall",L"Zeitregen"),
        pick(L"Storm",L"Sturm")
    };
    const wchar_t* labels[14]={
        pick(L"Rainy",L"Regenreich"),
        pick(L"Mostly cloudy",L"Wolkig"),
        pick(L"Mixed",L"Gemischt"),
        pick(L"Timefall only",L"Nur Regen"),
        pick(L"Cloudy only",L"Nur Wolken"),
        pick(L"Storm only",L"Nur Sturm"),
        pick(L"Sunny only",L"Nur Sonne"),
        pick(L"Rain without storms",L"Regen ohne Sturm"),
        pick(L"Mix without storms",L"Mix ohne Sturm"),
        pick(L"MULE · Rainy",L"MULE · Regen"),
        pick(L"MULE · Mixed",L"MULE · Gemischt"),
        pick(L"MULE · Cloudy",L"MULE · Wolken"),
        pick(L"MULE · Light rain",L"MULE · Regen mild"),
        pick(L"MULE · Mild mix",L"MULE · Mix mild")
    };
    const wchar_t* presetName[8]={
        pick(L"Midnight",L"Mitternacht"),
        pick(L"Night",L"Nacht"),
        pick(L"Morning",L"Morgen"),
        pick(L"Mid-morning",L"Vormittag"),
        pick(L"Noon",L"Mittag"),
        pick(L"Afternoon",L"Nachmittag"),
        pick(L"Evening",L"Abend"),
        pick(L"Late evening",L"Spätabend")
    };

    const wchar_t* displayKey(const wchar_t* key)const{
        if(!_wcsicmp(key,L"Einfg")||!_wcsicmp(key,L"Insert"))return pick(L"Insert",L"Einfg");
        if(!_wcsicmp(key,L"Pos1")||!_wcsicmp(key,L"Home"))return pick(L"Home",L"Pos1");
        if(!_wcsicmp(key,L"Ende")||!_wcsicmp(key,L"End"))return pick(L"End",L"Ende");
        if(!_wcsicmp(key,L"Entf")||!_wcsicmp(key,L"Delete"))return pick(L"Delete",L"Entf");
        return key;
    }
};
inline constexpr Captions englishText{Language::english},germanText{Language::german};
constexpr const Captions& captions(Language language){
    return language==Language::german?germanText:englishText;
}
}

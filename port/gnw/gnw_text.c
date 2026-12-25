/*
 * What the core says, in RETRO-GO's language. In flash with the engine
 * (openbor_core.ld): asked for between two writes to it, never during one.
 */
#include "gw_core_i18n.h"

const char *gnw_text_copying(void)
{
    static const gw_i18n_entry_t text[] = {
        { "en", "Loading this part of the game" },
        { "es", "Cargando esta parte del juego" },
        { "fr", "Chargement de cette partie du jeu" },
        { "de", "Dieser Teil des Spiels wird geladen" },
        { "it", "Caricamento di questa parte del gioco" },
        { "pt", "Carregando esta parte do jogo" },
        { "no", "Laster denne delen av spillet" },
        /* as RETRO-GO says it: these characters are in its fonts */
        { "ru", "\u041a\u044d\u0448\u0438\u0440\u043e\u0432\u0430\u043d\u0438\u0435 \u0438\u0433\u0440\u044b" },
        { "ja_jp", "\u30b2\u30fc\u30e0\u3092\u30ad\u30e3\u30c3\u30b7\u30e5\u4e2d" },
        { "ko_kr", "\uac8c\uc784 \uce90\uc2f1 \uc911" },
        { "zh_cn", "\u6b63\u5728\u7f13\u5b58\u6e38\u620f" },
        { "zh_tw", "\u5feb\u53d6\u904a\u6232\u4e2d" },
        GW_I18N_END
    };
    return gw_i18n(text);
}

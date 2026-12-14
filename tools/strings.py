# NineRay UI strings. Edit translations here, then run:
#     python tools/strings.py
# to regenerate src/strings.h (non-ASCII is written as \u escapes, so the
# header compiles correctly with any compiler/code page).
#
# Each entry: (ID, English, Russian). printf-style specifiers must match.

STRINGS = [
    # --- top bar / connection card -----------------------------------------------
    ("T_SETTINGS",     "Settings",                                 "Настройки"),
    ("S_OFF",          "Not connected",                            "Не подключено"),
    ("S_CONNECTING",   "Connecting…",                              "Подключение…"),
    ("S_RECONNECTING", "Reconnecting…",                            "Переподключение…"),
    ("S_ON",           "Connected",                                "Подключено"),
    ("S_STOPPING",     "Disconnecting…",                           "Отключение…"),
    ("S_PREPARING",    "Downloading components…",                  "Загрузка компонентов…"),
    ("S_FAILED",       "Connection failed",                        "Не удалось подключиться"),
    ("T_POWER_ON",     "Connect  (Space)",                         "Подключить  (Пробел)"),
    ("T_POWER_OFF",    "Disconnect  (Space)",                      "Отключить  (Пробел)"),
    ("S_NO_PROFILE",   "No server selected",                       "Сервер не выбран"),

    # --- routing ---------------------------------------------------------------------
    ("S_ROUTING",      "Routing",                                  "Маршрутизация"),
    ("N_BLOCKED",      "Only blocked sites",                       "Только заблокированное"),
    ("N_EXRU",         "Everything except Russia",                 "Всё, кроме РФ"),
    ("N_ALL",          "Everything through the server",            "Всё через сервер"),
    ("N_DIRECT",       "Everything direct",                        "Всё напрямую"),
    ("T_MODE_BLOCKED", "Only sites blocked in Russia go through the server\n(antifilter and re:filter lists)",
                       "Через сервер идут только сайты, заблокированные в РФ\n(списки antifilter и re:filter)"),
    ("T_MODE_EXRU",    "Everything goes through the server\nexcept Russian sites and IP addresses",
                       "Всё идёт через сервер,\nкроме российских сайтов и IP-адресов"),
    ("T_MODE_ALL",     "All traffic goes through the server",      "Весь трафик идёт через сервер"),
    ("F_ROUTE_TIP",    "Your list\nBase: %s\nRules: %d",           "Свой список\nБаза: %s\nПравил: %d"),
    ("T_ROUTE_MORE",   "List actions",                             "Действия со списком"),
    ("MA_NEW",         "New list",                                 "Новый список"),
    ("MA_DUP",         "Duplicate",                                "Дублировать"),
    ("MA_RENAME",      "Rename",                                   "Переименовать"),
    ("MA_EDIT",        "Edit rules…",                              "Изменить правила…"),
    ("MA_DELETE",      "Delete",                                   "Удалить"),
    ("MA_DELETE_Q",    "Delete for good?",                         "Точно удалить?"),
    ("MA_FOLDER",      "Open the lists folder",                    "Открыть папку со списками"),
    ("S_NEW_LIST",     "My list",                                  "Мой список"),
    ("M_LIST_EXISTS",  "A list with this name already exists",     "Список с таким именем уже есть"),
    ("M_LIST_APPLIED", "Routing list applied",                     "Список маршрутизации применён"),
    ("M_RULES_TIP",    "The list opens in Notepad. Save it and it applies by itself.",
                       "Список откроется в Блокноте. Сохраните его, и он применится сам."),
    ("F_RULES_BAD",    "Routing list: lines not understood: %s",   "Список маршрутизации: не распознаны строки %s"),

    # --- servers ---------------------------------------------------------------------
    ("S_SERVERS",      "Servers",                                  "Серверы"),
    ("L_PASTE",        "Paste",                                    "Вставить"),
    ("T_PASTE",        "Add servers from the clipboard  (Ctrl+V)", "Добавить серверы из буфера  (Ctrl+V)"),
    ("S_EMPTY",        "No servers yet",                           "Серверов пока нет"),
    ("S_EMPTY_HINT",   "Copy a vless:// or hysteria2:// link and press Ctrl+V",
                       "Скопируйте ссылку vless:// или hysteria2:// и нажмите Ctrl+V"),
    ("T_RENAME",       "Rename  (F2)",                             "Переименовать  (F2)"),
    ("T_DELETE",       "Delete  (Del)",                            "Удалить  (Del)"),
    ("L_DELETE_Q",     "Delete?",                                  "Удалить?"),
    ("S_INVALID",      "Link not recognised",                      "Ссылка не распознана"),
    ("F_DEFAULT_NAME", "Server %d",                                "Сервер %d"),
    ("T_SELECT",       "Use this server",                          "Использовать этот сервер"),

    # --- log -----------------------------------------------------------------------------
    ("S_LOG",          "Log",                                      "Журнал"),
    ("T_LOG",          "Core log  (L)",                            "Журнал ядра  (L)"),
    ("L_CLOSE",        "Close",                                    "Закрыть"),
    ("S_LOG_EMPTY",    "Nothing here yet",                         "Пока пусто"),
    ("F_LOG_START",    "--- starting %s: %s ---",                  "--- запуск %s: %s ---"),
    ("LOG_STOP",       "--- stopped ---",                          "--- остановлено ---"),

    # --- bottom bar / updates ----------------------------------------------------------
    ("T_UPDATE",       "Update NineRay, cores and rule lists  (F5)", "Обновить NineRay, ядра и списки  (F5)"),
    ("F_CORE_INFO",    "Xray %hs",                                 "Xray %hs"),
    ("F_RULES_INFO",   "lists from %s",                            "списки от %s"),
    ("S_NO_CORE",      "Cores are downloaded on the first connect", "Ядра скачаются при первом подключении"),
    ("U_CHECK",        "Checking for updates…",                    "Проверка обновлений…"),
    ("F_U_CORE",       "Downloading Xray… %d%%",                   "Загрузка Xray… %d%%"),
    ("F_U_WINTUN",     "Downloading Wintun… %d%%",                 "Загрузка Wintun… %d%%"),
    ("F_U_RULES",      "Downloading rule lists… %d%%",             "Загрузка списков… %d%%"),
    ("U_CORE",         "Downloading Xray…",                        "Загрузка Xray…"),
    ("U_WINTUN",       "Downloading Wintun…",                      "Загрузка Wintun…"),
    ("U_RULES",        "Downloading rule lists…",                  "Загрузка списков…"),
    ("F_U_SINGBOX",    "Downloading sing-box… %d%%",               "Загрузка sing-box… %d%%"),
    ("U_SINGBOX",      "Downloading sing-box…",                    "Загрузка sing-box…"),
    ("U_SRS",          "Downloading rule sets…",                   "Загрузка наборов правил…"),
    ("F_U_APP",        "Downloading the NineRay update… %d%%",     "Загрузка обновления NineRay… %d%%"),
    ("U_APP",          "Downloading the NineRay update…",          "Загрузка обновления NineRay…"),

    # --- messages (toasts) ----------------------------------------------------------------
    ("F_ADDED",        "Servers added: %d",                        "Добавлено серверов: %d"),
    ("F_ADDED_SKIP",   "Added: %d, skipped: %d",                   "Добавлено: %d, пропущено: %d"),
    ("M_NO_LINKS",     "No vless:// or hysteria2:// links in the clipboard", "В буфере нет ссылок vless:// или hysteria2://"),
    ("M_ALREADY",      "These servers are already in the list",    "Эти серверы уже есть в списке"),
    ("F_CORE_UPDATED", "Xray updated to %hs",                      "Xray обновлён до %hs"),
    ("F_SB_UPDATED",   "sing-box updated to %hs",                  "sing-box обновлён до %hs"),
    ("F_APP_UPDATED",  "NineRay updated to %hs",                   "NineRay обновлён до %hs"),
    ("M_CORES_UPDATED","Cores and rule lists updated",             "Ядра и списки обновлены"),
    ("M_RULES_UPDATED","Rule lists updated",                       "Списки обновлены"),
    ("M_UP_TO_DATE",   "Everything is up to date",                 "Всё актуально"),
    ("F_UPD_FAILED",   "Update failed: %s",                        "Не удалось обновить: %s"),
    ("M_NEED_PROFILE", "Add a server first (Ctrl+V)",              "Сначала добавьте сервер (Ctrl+V)"),
    ("M_NOT_ADMIN",    "TUN needs administrator rights: run NineRay as administrator",
                       "Для TUN нужны права администратора: запустите NineRay от имени администратора"),
    ("F_AUTOSTART_ERR","Autostart: %s",                            "Автозапуск: %s"),
    ("F_XRAY_EXIT",    "The core stopped (code %d)",               "Ядро остановилось (код %d)"),
    ("M_TIMEOUT",      "The core did not start in time",           "Ядро не запустилось вовремя"),
    ("M_NO_CORE",      "Components are missing: check the connection and press Update",
                       "Не хватает компонентов: проверьте интернет и нажмите «Обновить»"),
    ("M_TRAY",         "NineRay keeps running in the notification area",
                       "NineRay продолжает работать в области уведомлений"),

    # --- settings flyout -------------------------------------------------------------------
    ("S_SETTINGS",     "Settings",                                 "Настройки"),
    ("S_LANGUAGE",     "Language",                                 "Язык"),
    ("S_THEME",        "Theme",                                    "Тема"),
    ("L_THEME_SYSTEM", "System",                                   "Система"),
    ("L_THEME_LIGHT",  "Light",                                    "Светлая"),
    ("L_THEME_DARK",   "Dark",                                     "Тёмная"),
    ("S_AUTOSTART",    "Start with Windows",                       "Запуск вместе с Windows"),
    ("S_CONNECT_START","Connect on launch",                        "Подключаться при запуске"),
    ("S_AUTO_UPDATE",  "Update automatically",                     "Обновлять автоматически"),
    ("S_IPV6",         "IPv6 through the tunnel",                  "IPv6 через туннель"),
    ("S_LEAK",         "DNS leak protection",                      "Защита от утечек DNS"),
    ("S_ADS",          "Block ads",                                "Блокировать рекламу"),
    ("S_CLOSE_TRAY",   "Close button hides to tray",               "Крестик сворачивает в трей"),
    ("L_OFF",          "Off",                                      "Выкл"),
    ("L_ON",           "On",                                       "Вкл"),
    ("F_LOCAL_PROXY",  "Local proxy for apps: SOCKS5 127.0.0.1:%d, HTTP :%d",
                       "Локальный прокси для программ: SOCKS5 127.0.0.1:%d, HTTP :%d"),
    ("F_ABOUT",        "NineRay %hs  ·  shell for Xray and sing-box  ·  haos9cr",
                       "NineRay %hs  ·  оболочка для Xray и sing-box  ·  haos9cr"),

    # --- tray ---------------------------------------------------------------------------------
    ("TR_OPEN",        "Open NineRay",                             "Открыть NineRay"),
    ("TR_CONNECT",     "Connect",                                  "Подключить"),
    ("TR_DISCONNECT",  "Disconnect",                               "Отключить"),
    ("TR_EXIT",        "Exit",                                     "Выход"),
    ("F_TIP_ON",       "NineRay: connected (%s)",                  "NineRay: подключено (%s)"),
    ("TIP_OFF",        "NineRay: not connected",                   "NineRay: не подключено"),

    # --- routing list file template ({base} is replaced) ---------------------------------
    ("ROUTING_TEMPLATE",
     "# NineRay routing list. Save the file and it applies by itself.\n"
     "#\n"
     "# base: what happens to all other traffic\n"
     "#   blocked    only what's blocked in Russia goes through the server\n"
     "#   except-ru  everything through the server except Russian sites\n"
     "#   all        everything through the server\n"
     "#   direct     everything direct (only the rules below use the server)\n"
     "base = {base}\n"
     "#\n"
     "# Sections: [proxy] through the server, [direct] bypass it, [block] drop.\n"
     "# They take priority over base; checked in this order: block, direct, proxy.\n"
     "# One rule per line; several conditions on one line separated by spaces mean AND:\n"
     "#   example.com            the domain and its subdomains\n"
     "#   full:api.example.com   exactly this host\n"
     "#   keyword:torrent        any domain containing the word\n"
     "#   regexp:^ads\\.          a regular expression\n"
     "#   geosite:youtube        a ready-made list (discord, openai, google, meta, ...)\n"
     "#   1.2.3.4   10.0.0.0/8   geoip:telegram\n"
     "#   process:steam.exe      a program (case-sensitive)\n"
     "#   port:443   port:27000-27100   port:80,443\n"
     "#   tcp   udp              kind of traffic\n"
     "#   example.com port:443   AND example: the domain, only on port 443\n"
     "#\n"
     "# Clash-style lines work anywhere in the file:\n"
     "#   DOMAIN-SUFFIX,t.me,PROXY\n"
     "#   IP-CIDR,91.108.4.0/22,PROXY,no-resolve\n"
     "#   PROCESS-NAME,steam.exe,DIRECT\n"
     "#   AND,((DST-PORT,443),(NETWORK,UDP)),REJECT\n"
     "#   MATCH,DIRECT           replaces base: everything else goes direct\n"
     "\n"
     "[proxy]\n"
     "\n"
     "[direct]\n"
     "\n"
     "[block]\n",
     "# Список маршрутизации NineRay. Сохраните файл, и он применится сам.\n"
     "#\n"
     "# base: что делать со всем остальным трафиком\n"
     "#   blocked    через сервер только заблокированное в РФ\n"
     "#   except-ru  всё через сервер, кроме российских сайтов\n"
     "#   all        всё через сервер\n"
     "#   direct     всё напрямую (через сервер только правила ниже)\n"
     "base = {base}\n"
     "#\n"
     "# Секции: [proxy] через сервер, [direct] напрямую, [block] блокировать.\n"
     "# Они главнее base; проверяются в порядке block, direct, proxy.\n"
     "# Одно правило на строку; несколько условий через пробел работают как «И»:\n"
     "#   example.com            домен и все его поддомены\n"
     "#   full:api.example.com   только этот адрес\n"
     "#   keyword:torrent        все домены, где встречается слово\n"
     "#   regexp:^ads\\.          регулярное выражение\n"
     "#   geosite:youtube        готовый список (discord, openai, google, meta, ...)\n"
     "#   1.2.3.4   10.0.0.0/8   geoip:telegram\n"
     "#   process:steam.exe      программа (регистр букв важен)\n"
     "#   port:443   port:27000-27100   port:80,443\n"
     "#   tcp   udp              тип трафика\n"
     "#   example.com port:443   пример «И»: домен, только на 443 порту\n"
     "#\n"
     "# Строки в стиле Clash работают в любом месте файла:\n"
     "#   DOMAIN-SUFFIX,t.me,PROXY\n"
     "#   IP-CIDR,91.108.4.0/22,PROXY,no-resolve\n"
     "#   PROCESS-NAME,steam.exe,DIRECT\n"
     "#   AND,((DST-PORT,443),(NETWORK,UDP)),REJECT\n"
     "#   MATCH,DIRECT           заменяет base: всё остальное напрямую\n"
     "\n"
     "[proxy]\n"
     "\n"
     "[direct]\n"
     "\n"
     "[block]\n"),
]


def esc(s):
    out = []
    for ch in s:
        o = ord(ch)
        if ch == "\\": out.append("\\\\")
        elif ch == "\"": out.append("\\\"")
        elif ch == "\n": out.append("\\n")
        elif 32 <= o < 127: out.append(ch)
        else: out.append("\\u%04X" % o)
    return "L\"" + "".join(out) + "\""


def main():
    import os, re
    ids = [e[0] for e in STRINGS]
    assert len(ids) == len(set(ids)), "duplicate string ids"
    spec = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hs|ls|[dusfxXc%])")
    for i, en, ru in STRINGS:
        assert spec.findall(en) == spec.findall(ru), "format mismatch in " + i
    lines = [
        "// Generated by tools/strings.py - edit translations there, not here.",
        "#pragma once",
        "",
        "enum StrId {",
    ]
    lines += ["    %s," % i for i in ids]
    lines += ["    STR_COUNT", "};", "", "enum Language { LANG_EN = 0, LANG_RU, LANG_COUNT };", ""]
    for name, col in (("kStrEn", 1), ("kStrRu", 2)):
        lines.append("static const wchar_t* const %s[STR_COUNT] = {" % name)
        lines += ["    %s,   // %s" % (esc(e[col]), e[0]) for e in STRINGS]
        lines.append("};")
        lines.append("")
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "..", "src", "strings.h")
    with open(out, "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(lines))
    print("wrote", os.path.normpath(out), "-", len(ids), "strings")


if __name__ == "__main__":
    main()

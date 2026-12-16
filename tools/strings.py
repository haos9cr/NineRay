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
    ("MA_TEXT",        "Open in Notepad",                          "Открыть в Блокноте"),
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
    ("F_LOG_OTHER_VPN", "--- another VPN adapter is up: %s. Two VPN tunnels at once break each other's routes",
                        "--- активен адаптер другого VPN: %s. Два VPN-туннеля одновременно ломают друг другу маршруты"),
    ("F_OTHER_VPN",    "Another VPN is on (%s): turn it off first, two at once conflict",
                       "Включён другой VPN (%s): сначала отключите его, два одновременно конфликтуют"),
    ("LOG_TUN_BUSY",   "--- the previous TUN adapter is still being removed, starting anyway",
                       "--- прежний TUN-адаптер ещё удаляется, запускаю всё равно"),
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

    # --- settings page ---------------------------------------------------------------------
    # --- rules editor ------------------------------------------------------------------
    ("F_RULES_TITLE",  "Rules: %s",                                "Правила: %s"),
    ("R_SUB",          "Changes take effect after \u201cSave\u201d",     "Изменения вступят в силу после «Сохранить»"),
    ("L_CANCEL",       "Cancel",                                   "Отмена"),
    ("M_RULES_SAVED",  "Rules saved",                              "Правила сохранены"),
    ("M_RULES_APPLYING", "Rules changed, reconnecting\u2026",      "Правила изменены, переподключаюсь\u2026"),
    ("M_UNSAVED",      "There are unsaved changes: \u201cSave\u201d or \u201cCancel\u201d",
                       "Есть несохранённые изменения: «Сохранить» или «Отмена»"),
    ("M_SAVE_FIRST",   "Save or cancel the changes first",         "Сначала сохраните или отмените изменения"),
    ("SEC_R_GENERAL",  "General",                                  "Общее"),
    ("S_R_BASE",       "Everything else",                          "Остальной трафик"),
    ("D_R_BASE",       "What happens to traffic that no rule below matches",
                       "Что делать с трафиком, который не попал ни под одно правило ниже"),
    ("SEC_R_APPS",     "Apps",                                     "Приложения"),
    ("S_R_APPMODE",    "Which apps use the VPN",                   "Какие приложения работают через VPN"),
    ("C_APPS_ALL",     "All apps",                                 "Все приложения"),
    ("C_APPS_EXCEPT",  "All except the selected",                  "Все, кроме выбранных"),
    ("C_APPS_ONLY",    "Only the selected",                        "Только выбранные"),
    ("D_APPS_ALL",     "Every app follows the rules below",        "Все приложения подчиняются правилам ниже"),
    ("D_APPS_EXCEPT",  "The selected apps always go direct, bypassing the VPN",
                       "Выбранные приложения всегда идут напрямую, мимо VPN"),
    ("D_APPS_ONLY",    "Only the selected apps use the VPN (by the rules below); all others go direct",
                       "Через VPN идут только выбранные приложения (по правилам ниже), остальные — напрямую"),
    ("W_APPS_TUN",     "Choosing apps works only with TUN on",     "Выбор приложений работает только при включённом TUN"),
    ("W_APPS_EMPTY",   "The list is empty, so this mode does nothing yet",
                       "Список пуст, поэтому режим пока ни на что не влияет"),
    ("L_RUNNING",      "Running apps…",                            "Из запущенных…"),
    ("L_BROWSE",       "Choose a file…",                           "Выбрать файл…"),
    ("L_ADD",          "Add",                                      "Добавить"),
    ("L_CATEGORY",     "Category",                                 "Категория"),
    ("L_PROGRAMS",     "Programs",                                 "Программы"),
    ("P_APP",          "Process name, e.g. Telegram.exe",          "Имя процесса, например Telegram.exe"),
    ("P_RULE",         "Domain, IP, geosite:…, port:…",            "Домен, IP, geosite:…, port:…"),
    ("H_RULE",         "example.com  ·  full:api.example.com  ·  keyword:word  ·  geosite:youtube  ·  1.2.3.0/24  ·  geoip:telegram  ·  port:443  ·  udp  ·  process:app.exe",
                       "example.com  ·  full:api.example.com  ·  keyword:слово  ·  geosite:youtube  ·  1.2.3.0/24  ·  geoip:telegram  ·  port:443  ·  udp  ·  process:app.exe"),
    ("S_APPS_EMPTY",   "No apps selected",                         "Приложения не выбраны"),
    ("S_RULES_EMPTY",  "No rules",                                 "Правил нет"),
    ("SEC_R_PROXY",    "Through the VPN",                          "Через VPN"),
    ("SEC_R_DIRECT",   "Direct",                                   "Напрямую"),
    ("SEC_R_BLOCK",    "Blocked",                                  "Блокировать"),
    ("SEC_R_MORE",     "More",                                     "Дополнительно"),
    ("S_R_TEXT",       "Edit as text",                             "Редактировать как текст"),
    ("D_R_TEXT",       "Opens the list file in Notepad, with format help",
                       "Открывает файл списка в Блокноте, с подсказкой по формату"),
    ("S_R_OTHER",      "Other lines in the file",                  "Прочие строки файла"),
    ("F_RULE_BAD",     "Not a rule this list understands: %s",     "Такое правило не распознано: %s"),
    ("M_RULE_DUP",     "Already in the list",                      "Уже есть в списке"),
    ("M_APP_BAD",      "That doesn't look like a program name",    "Это не похоже на имя программы"),
    ("F_PRESET_COPY",  "Built-in lists can't be changed, so this is a copy: %s",
                       "Встроенные списки не меняются, поэтому создана копия: %s"),
    ("C_CAT_RU",       "Russian sites",                            "Российские сайты"),
    ("C_CAT_ADS",      "Ads and trackers",                         "Реклама и трекеры"),
    ("T_REMOVE",       "Remove",                                   "Убрать"),
    ("S_PICK_TITLE",   "Running apps",                             "Запущенные приложения"),
    ("D_PICK",         "Programs with open windows. Click one to add it, click again to remove it. For others use \u201cChoose a file\u201d.",
                       "Программы с открытыми окнами. Нажмите, чтобы добавить, повторно — чтобы убрать. Остальные можно добавить через «Выбрать файл»."),
    ("P_FILTER",       "Search",                                   "Поиск"),
    ("L_REFRESH",      "Refresh",                                  "Обновить"),
    ("S_PICK_EMPTY",   "Nothing found",                            "Ничего не найдено"),
    # --- subscriptions -------------------------------------------------------------------
    ("SEC_SUBS",       "Subscriptions",                            "Подписки"),
    ("S_SUBS_NONE",    "No subscriptions",                         "Подписок нет"),
    ("D_SUBS_NONE",    "Copy a subscription link (https://\u2026) and paste it the same way as a server link",
                       "Скопируйте ссылку подписки (https://\u2026) и вставьте её так же, как ссылку на сервер"),
    ("F_SUB_SERVERS",  "Servers: %d",                              "Серверов: %d"),
    ("F_SUB_UPDATED_AT", "updated %s",                             "обновлено %s"),
    ("S_SUB_NEVER",    "not updated yet",                          "ещё не обновлялась"),
    ("F_SUB_EVERY",    "every %d h",                               "каждые %d ч"),
    ("F_SUB_UNTIL",    "until %s",                                 "до %s"),
    ("F_SUB_TRAFFIC",  "%s of %s used",                            "израсходовано %s из %s"),
    ("S_SUB_UPDATING", "Updating\u2026",                          "Обновление\u2026"),
    ("F_SUB_ERROR",    "error: %s",                                "ошибка: %s"),
    ("T_SUB_REFRESH",  "Update now",                               "Обновить сейчас"),
    ("T_SUB_DELETE",   "Delete the subscription and its servers",  "Удалить подписку и её серверы"),
    ("L_SUB_DELETE_Q", "Delete with servers?",                     "Удалить с серверами?"),
    ("F_SUB_ADDED",    "Subscription added: %s",                   "Подписка добавлена: %s"),
    ("M_SUB_EXISTS",   "This subscription is already added; updating it",
                       "Эта подписка уже добавлена, обновляю её"),
    ("F_SUB_DONE",     "%s: servers %d",                           "%s: серверов %d"),
    ("M_SUB_EMPTY",    "the subscription has no servers",          "в подписке нет ни одного сервера"),
    ("F_SUB_FAILED",   "%s: couldn't update (%s)",                 "%s: не удалось обновить (%s)"),
    ("F_HTTP_STATUS",  "server answered %d",                       "сервер ответил %d"),
    ("F_LOG_SUB",      "--- subscription %s: %s",                  "--- подписка %s: %s"),
    # --- server list groups, tests, traffic check ----------------------------------------
    ("S_SAVED",        "Saved",                                    "Сохранённые"),
    ("T_SUB_RENAME",   "Rename the subscription",                  "Переименовать подписку"),
    ("T_GROUP_TOGGLE", "Collapse or expand",                       "Свернуть или развернуть"),
    ("L_TEST",         "Test",                                     "Тест"),
    ("T_TEST",         "Check the servers' delay or speed",        "Проверить задержку или скорость серверов"),
    ("T_TEST_ONE",     "Check this server",                        "Проверить этот сервер"),
    ("MT_PING",        "Delay",                                    "Задержка"),
    ("MT_SPEED",       "Download speed",                           "Скорость загрузки"),
    ("MT_PING_ALL",    "Delay of all servers",                     "Задержка всех серверов"),
    ("MT_SPEED_ALL",   "Speed of all servers",                     "Скорость всех серверов"),
    ("MT_STOP",        "Stop checking",                            "Остановить проверку"),
    ("MT_CLEAR",       "Clear the results",                        "Сбросить результаты"),
    ("F_RES_MS",       "%d ms",                                    "%d мс"),
    ("F_RES_MBPS",     "%s Mbit/s",                                "%s Мбит/с"),
    ("S_RES_FAIL",     "no answer",                                "нет ответа"),
    ("F_LOG_TEST",     "--- check %s: %s",                         "--- проверка %s: %s"),
    ("S_NO_TRAFFIC",   "No internet through the VPN",              "Нет интернета через VPN"),
    ("F_CHECK_FAIL",   "the server doesn't pass traffic (%s)",     "сервер не пропускает трафик (%s)"),
    ("F_LOG_CHECK",    "--- traffic check: %s",                    "--- проверка трафика: %s"),
    ("S_CHECK_OK",     "traffic goes through the server",          "трафик идёт через сервер"),
    # --- automatic server choice ------------------------------------------------------------
    ("S_PREFER_HY2",   "Prefer Hysteria2",                         "Предпочитать Hysteria2"),
    ("D_PREFER_HY2",   "When a server is chosen automatically, a working Hysteria2 server wins",
                       "При автовыборе сервера побеждает рабочий сервер Hysteria2"),
    ("MT_PICK_BEST",   "Pick the best server",                     "Выбрать лучший сервер"),
    ("S_PICKING",      "Checking the servers\u2026",               "Проверяю серверы\u2026"),
    ("F_PICK_DONE",    "Server chosen: %s",                        "Выбран сервер: %s"),
    ("M_PICK_NONE",    "No server answered; keeping the current one", "Ни один сервер не ответил, оставлен текущий"),
    ("S_PAGE_TITLE",   "Settings",                                 "Параметры"),
    ("T_BACK",         "Back  (Esc)",                              "Назад  (Esc)"),
    ("SEC_CONNECTION", "Connection",                               "Подключение"),
    ("SEC_DNS",        "DNS and routing",                          "DNS и маршрутизация"),
    ("SEC_BYPASS",     "Getting past blocking",                    "Обход блокировок"),
    ("SEC_TUN",        "TUN adapter",                              "TUN-адаптер"),
    ("SEC_APP",        "App",                                      "Приложение"),
    ("SEC_LOG",        "Log and diagnostics",                      "Журнал и диагностика"),
    ("SEC_ABOUT",      "About",                                    "О программе"),
    ("D_CONNECT_START","Turn the VPN on as soon as NineRay starts", "Сразу включать VPN при запуске NineRay"),
    ("D_AUTOSTART",    "No UAC prompt, straight to the notification area", "Без окна UAC, сразу в область уведомлений"),
    ("D_CLOSE_TRAY",   "NineRay keeps running in the notification area", "NineRay продолжает работать в области уведомлений"),
    ("D_AUTO_UPDATE",  "NineRay, cores and rule lists, once a day", "NineRay, ядра и списки, раз в сутки"),
    ("S_DNS_REMOTE",   "DNS for sites through the server",         "DNS для сайтов через сервер"),
    ("D_DNS_REMOTE",   "Encrypted (DoH), queries go through the server", "Шифрованный DoH, запросы идут через сервер"),
    ("S_DNS_DIRECT",   "DNS for direct sites",                     "DNS для прямых сайтов"),
    ("D_DNS_DIRECT",   "Russian sites and everything in [direct]", "Российские сайты и всё из [direct]"),
    ("S_FAKEIP",       "FakeIP",                                   "FakeIP"),
    ("D_FAKEIP",       "Apps get placeholder addresses, routing goes strictly by name", "Программы получают подставные адреса, маршрутизация строго по домену"),
    ("D_IPV6",         "Send IPv6 traffic through the VPN too",    "Пускать IPv6-трафик тоже через VPN"),
    ("D_LEAK",         "Blocks DNS queries that try to bypass the tunnel", "Блокирует DNS-запросы в обход туннеля"),
    ("D_ADS",          "The category-ads-all list",                "Список category-ads-all"),
    ("S_FRAGMENT",     "TLS fragmentation",                        "Фрагментация TLS"),
    ("D_FRAGMENT",     "Splits the TLS handshake so DPI can't read the site name", "Делит рукопожатие TLS, чтобы DPI не прочитал имя сайта"),
    ("C_FRAG_OFF",     "Off",                                      "Выкл"),
    ("C_FRAG_SERVER",  "Connection to the server",                 "Подключение к серверу"),
    ("C_FRAG_ALL",     "Server and direct sites",                  "Сервер и прямые сайты"),
    ("S_MUX",          "Multiplexing (Mux)",                       "Мультиплексирование (Mux)"),
    ("D_MUX",          "Several connections in one. VLESS without Vision only", "Несколько соединений в одном. Только VLESS без Vision"),
    ("S_HY2_UP",       "Hysteria2: upload speed",                  "Hysteria2: скорость отдачи"),
    ("D_HY2_UP",       "Set both speeds to switch to Brutal; Auto uses BBR", "Если указаны обе скорости, работает Brutal; «Авто» — BBR"),
    ("S_HY2_DOWN",     "Hysteria2: download speed",                "Hysteria2: скорость загрузки"),
    ("D_HY2_DOWN",     "Your connection's real speed",             "Реальная скорость твоего канала"),
    ("S_HY2_HOP",      "Hysteria2: port hopping",                  "Hysteria2: смена портов"),
    ("D_HY2_HOP",      "How often to switch ports when the server supports it", "Как часто менять порт, если сервер это поддерживает"),
    ("C_AUTO",         "Auto",                                     "Авто"),
    ("F_MBPS",         "%d Mbit/s",                                "%d Мбит/с"),
    ("F_SECONDS",      "%d s",                                     "%d с"),
    ("S_TUN_STACK",    "Network stack",                            "Сетевой стек"),
    ("D_TUN_STACK",    "sing-box: try gvisor if some apps misbehave", "sing-box: если что-то работает странно, попробуйте gvisor"),
    ("S_TUN_MTU",      "MTU",                                      "MTU"),
    ("D_TUN_MTU",      "A smaller value can help on networks with fragmentation problems", "Меньшее значение помогает в сетях с проблемами фрагментации"),
    ("D_LANGUAGE",     "",                                         ""),
    ("D_THEME",        "",                                         ""),
    ("S_LOG_FILE",     "Write the log to a file",                  "Записывать журнал в файл"),
    ("D_LOG_FILE",     "%APPDATA%\\NineRay\\logs; passwords and addresses are masked", "%APPDATA%\\NineRay\\logs; пароли и адреса скрыты"),
    ("S_LOG_LEVEL",    "Log detail",                               "Подробность журнала"),
    ("D_LOG_LEVEL",    "Choose Debug when hunting a problem",      "Для поиска проблем выбери «Отладка»"),
    ("C_LOG_WARN",     "Warnings",                                 "Предупреждения"),
    ("C_LOG_INFO",     "Info",                                     "Информация"),
    ("C_LOG_DEBUG",    "Debug",                                    "Отладка"),
    ("S_REPORT",       "Diagnostic report",                        "Отчёт для диагностики"),
    ("D_REPORT",       "Log, settings and the core config without passwords, in one file", "Журнал, настройки и конфиг ядра без паролей в одном файле"),
    ("L_SAVE",         "Save",                                     "Сохранить"),
    ("S_LOG_DIR",      "Log folder",                               "Папка журналов"),
    ("L_OPEN",         "Open",                                     "Открыть"),
    ("S_LOCAL_PROXY",  "Local proxy",                              "Локальный прокси"),
    ("F_LOCAL_PROXY2", "SOCKS5 127.0.0.1:%d, HTTP 127.0.0.1:%d",   "SOCKS5 127.0.0.1:%d, HTTP 127.0.0.1:%d"),
    ("L_CHECK_UPD",    "Check for updates",                        "Проверить обновления"),
    ("F_ABOUT_TITLE",  "NineRay %hs",                              "NineRay %hs"),
    ("S_NOT_INSTALLED","not installed",                            "не установлен"),
    ("M_REPORT_SAVED", "Report saved",                             "Отчёт сохранён"),
    ("L_ON2",          "On",                                       "Вкл."),
    ("L_OFF2",         "Off",                                      "Откл."),
    ("S_TUN",          "TUN",                                      "TUN"),
    ("T_TUN_ON",       "TUN on: all programs go through NineRay\nClick to switch to system proxy mode",
                       "TUN включён: через NineRay идут все программы\nНажми, чтобы перейти в режим системного прокси"),
    ("T_TUN_OFF",      "System proxy mode: browsers and apps that use\nthe Windows proxy (127.0.0.1:%d)\nClick to turn TUN on",
                       "Режим системного прокси: браузеры и программы,\nкоторые используют прокси Windows (127.0.0.1:%d)\nНажми, чтобы включить TUN"),
    ("S_MODE_PROXY",   "system proxy",                             "системный прокси"),
    ("DNS_YANDEX",     "Yandex (77.88.8.8)",                       "Яндекс (77.88.8.8)"),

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
     "# apps: which programs use the VPN (works with TUN on)\n"
     "#   all     every program follows the rules\n"
     "#   except  programs listed under [apps] always go direct\n"
     "#   only    only programs under [apps] use the VPN (by the rules), the rest go direct\n"
     "apps = all\n"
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
     "[apps]\n"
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
     "# apps: какие программы работают через VPN (нужен включённый TUN)\n"
     "#   all     все программы подчиняются правилам\n"
     "#   except  программы из [apps] всегда идут напрямую\n"
     "#   only    через VPN идут только программы из [apps] (по правилам), остальные напрямую\n"
     "apps = all\n"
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
     "[apps]\n"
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

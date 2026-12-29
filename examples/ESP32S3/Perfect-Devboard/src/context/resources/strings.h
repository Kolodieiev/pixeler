#pragma once
#include <stdint.h>

// Файл містить рядки, що повторюються в більше, ніж одному контексті.
// Інші рядки знаходяться безпосередньо у cpp файлах контексту.

const char STR_AUTHOR[] = "Автор: @Kolodieiev";
const char STR_FIRM_VER[] = "Версія прошивки: ";
const char STR_FIRM_VER_NUM[] = "0.0.1";

const char STR_INVALID_FILENAME_CHARS[] = "\\/:*?\"<>|";
const char STR_EMPTY[] = "";
const char STR_VALUE_ONE[] = "1";
const char STR_VALUE_ZERO[] = "0";
const char STR_NONE[] = "NONE";
const char STR_OK[] = "OK";
const char STR_SELECT[] = "Вибір";
const char STR_DELETE[] = "Видалити";
const char STR_REMOVING[] = "Видалення";
const char STR_EXECUTE[] = "Виконати";
const char STR_DISABLE[] = "Вимкнути";
const char STR_DISABLED[] = "Вимкнено";
const char STR_PASTE[] = "Вставити";
const char STR_REJECT[] = "Відхилити";
const char STR_CANCEL[] = "Відмінити";
const char STR_CANCELING[] = "Відміна";
const char STR_EXIT[] = "Вихід";
const char STR_LOADING[] = "Завантаження";
const char STR_APPLY[] = "Застосувати";
const char STR_SAVE[] = "Зберегти";
const char STR_CHANGE[] = "Змінити";
const char STR_STOP[] = "Зупинити";
const char STR_COPY[] = "Копіювати";
const char STR_COPYING[] = "Копіювання";
const char STR_MENU[] = "Меню";
const char STR_BACK[] = "Назад";
const char STR_PREFERENCES[] = "Налаштування";
const char STR_FAIL[] = "Невдача";
const char STR_UPDATE[] = "Оновити";
const char STR_UPDATING[] = "Оновлення";
const char STR_GET[] = "Отримати";
const char STR_WAIT[] = "Очікуйте";
const char STR_PAUSE[] = "Пауза";
const char STR_MOVE[] = "Перемістити";
const char STR_RENAME[] = "Перейменувати";
const char STR_LIGHT[] = "Підсвітка";
const char STR_NOTIFICATION[] = "Повідомлення";
const char STR_SHARE[] = "Поділитися";
const char STR_CONNECT_TO[] = "Приєднатися";
const char STR_CONFIRM[] = "Прийняти";
const char STR_CONTINUE[] = "Продовжити";
const char STR_EDIT[] = "Редагувати";
const char STR_START[] = "Розпочати";
const char STR_CREATE[] = "Створити";
const char STR_ERASE[] = "Стерти";
const char STR_ENABLE[] = "Увімкнути";
const char STR_ENABLED[] = "Увімкнено";
const char STR_SUCCESS[] = "Успішно";
//
const char STR_PREF_BRIGHT[] = "brightness";
const char STR_PREF_MONO_AUDIO[] = "forcemono";
const char STR_PREF_AUDIO_AMP[] = "audioamp";
const char STR_PREF_LED_GREET[] = "ledgreeting";
const char STR_PREF_FS_AP_SSID[] = "fsapssid";
const char STR_PREF_FS_AP_PWD[] = "fsappwd";
const char STR_PREF_WIFI_AUTOCONNECT[] = "wifiautoconn";
const char STR_PREF_WIFI_LAST_SSID[] = "lastssid";
const char STR_FILE_SETTINGS_DIR[] = "files";
const char STR_PREF_SHOW_HIDDEN[] = "show_hidden";
const char STR_PREF_LAST_DIRECTORY[] = "last_directory";
//
const char STR_SD_ERR[] = "SD не примонтовано";
const char STR_DISPLAY_ON_ERROR[] = "Не вдалося увімкнути живлення дисплея";
//
const char STR_AP_NAME[] = "SSID:";
const char STR_AP_PWD[] = "PASSWORD:";
const char STR_REM_IP[] = "192.168.4.1";
const char STR_DEF_NAME[] = "Player_1";
const char STR_DEF_SSID[] = "Pixeler";
const char STR_DEF_PWD[] = "12345678";

//
const char STR_NEW_DIR[] = "Новий каталог";
const char STR_ROOT[] = "/";
const char STR_READ_MODE[] = "rb";
const char STR_LUA_EXT[] = ".lua";
const char STR_JAR_EXTENSIONS[] = ".jar";
const char STR_TXT_EXT[] = ".txt";
const char STR_MP3_EXT[] = ".mp3";
const char STR_AAC_EXT[] = ".aac";
const char STR_FLAC_EXT[] = ".flac";
const char STR_FM_EXT[] = ".fm";
const char STR_JPEG_EXT[] = ".jpeg";
const char STR_JPG_EXT[] = ".jpg";
const char STR_PNG_EXT[] = ".png";
//
const char STR_BRIGHT[] = "Яскравість";
const char STR_WIFI_POWER[] = "Потужність WiFi";
//
const char STR_PREF_NICKNAME[] = "nickname";
const char STR_PREF_SERVER_SSID[] = "serverssid";
const char STR_PREF_SERVER_PWD[] = "serverpwd";
//
const char STR_MODE_ONE_PL[] = "Один гравець";
const char STR_MODE_TWO_PL[] = "Два гравці";
const char STR_MODE_CLIENT[] = "Клієнт";
const char STR_MODE_SERVER[] = "Сервер";
const char STR_NICKNAME[] = "Нікнейм";
const char STR_SERV_NAME[] = "Назва сервера";
const char STR_SERV_PWD[] = "Пароль до сервера";
//
const char STR_MISSING_CLIENTS[] = "Клієнти наразі відсутні";
const char STR_WANTS_TO_JOIN[] = "Клієнт хоче приєднатися:";
const char STR_KICK_CLIENT[] = "Відключити клієнта";
const char STR_OPEN_LOBBY[] = "Відкрити лоббі";
const char STR_CLOSE_LOBBY[] = "Закрити лоббі";
const char STR_START_GAME[] = "Розпочати гру";
const char STR_END_GAME[] = "Завершити гру";
const char STR_ACCEPT_WAY[] = "Прийняти -> BTN_OK";
const char STR_REJECT_WAY[] = "Відхилити -> BTN_BACK";
//
const char STR_AP_SCANNING[] = "Зачекайте, відбувається сканування";
const char STR_AP_NOT_FOUND[] = "Точки доступу не виявлено";
const char STR_ENTER_PWD[] = "Введіть пароль до: ";
const char STR_AP_CONNECT[] = "Підключення до точки доступу";
const char STR_AP_CONNECT_ERR[] = "Помилка підключення до точки доступу";
const char STR_SERVER_CONNECT[] = "Підключення до сервера";
const char STR_SERVER_CONNECT_ERR[] = "Помилка підключення до сервера";
const char STR_WAITING_GAME[] = "Очікуйте запуск гри";
const char STR_CLIENT_DISCONNECTED[] = "Втрачено з'єднання з сервером";
//
const char STR_ERR_INCORRECT_SERVER[] = "Некоректний сервер гри";
const char STR_ERR_INCORRECT_NAME[] = "Некоректний нікнейм";
const char STR_ERR_ACCESS_DENIED[] = "В приєднанні відмовлено";
const char STR_ERR_SERVER_BUSY[] = "Сервер зайнятий";
const char STR_ERR_UNKNOWN[] = "Невідома помилка";
//
static constexpr char MP3_SPEAKER_ON_ERROR[] = "Не вдалося увімкнути живлення динаміка";
static constexpr char MP3_SPEAKER_OFF_ERROR[] = "Не вдалося вимкнути живлення динаміка";
//
const char STR_EMPTY_BAT[] = "0.00";
//
const char STR_WALLPP_FILENAME[] = "wallpp";

//
const char STR_CHESS_GAME_DIR[] = "chess";
const char STR_CHESS_GAME_ID[] = "chess_server";
const char STR_TEMP_PROFILE[] = "Тимчасовий профіль";
const char STR_NEW_PROFILE[] = "Новий профіль";
const char STR_ERR_INA219[] = "INA219 не відповідає";
const char STR_ERR_UNIMPLEMENTED_FUNC[] = "Не реалізована функція";
const char STR_ERR_START_TASK[] = "Помилка запуску задачі";

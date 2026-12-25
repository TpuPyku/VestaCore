// vlicwhy.h - why a program does not take the key (VestaLicense.key), for its user (the user 2026-12-25: said on every
// license screen, not only BoomboxCE's; a user's key "was not seen" with nothing to go by). Pure.
#ifndef VLICWHY_H
#define VLICWHY_H

#include "vlicense.h"

struct LicenseWhy {
    const wchar_t* what;   // the reason in a few words, "" - the key does
    const wchar_t* todo;   // what to do about it
};

// level, found: LicenseUnitLevel's; need: the level the program asks (LICENSE_SUPPORTER, LICENSE_COAUTHOR); idKnown:
// the unit's ID is there (it comes from the MCU some seconds after VestaHome's start)
inline LicenseWhy LicenseWhyNot(int level, int need, bool idKnown, bool found)
{
    LicenseWhy ok = { L"", L"" };
    LicenseWhy id = { L"проверю, когда ГУ сообщит свой ID", L"подождите минуту после включения" };
    LicenseWhy none = { L"файл не найден", L"положите VestaLicense.key в \\ResidentFlash\\VestaHome" };
    LicenseWhy low = { L"найден, но это ключ подписчика", L"нужен ключ уровня «Соавторы»" };
    LicenseWhy other = { L"найден, но не подходит", L"он от другой ГУ или файл повреждён: пришлите ID" };
    return level >= need ? ok : !idKnown ? id : !found ? none : level > LICENSE_NONE ? low : other;
}

#endif

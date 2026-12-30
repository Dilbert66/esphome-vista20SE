#pragma once

#include "esphome/core/log.h"

namespace esphome
{
namespace alarm_panel
{

// Description of a Contact ID event code. The first letter tells what the event's data is: Z for a zone, U for a user.
const LogString *contactIdText(int code);

}  // namespace alarm_panel
}  // namespace esphome

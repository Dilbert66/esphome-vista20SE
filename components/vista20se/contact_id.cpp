#include "contact_id.h"

namespace esphome
{
namespace alarm_panel
{

const LogString *contactIdText(int code)
{
  switch (code)
  {
    case 100:
      return LOG_STR("ZMedical");
    case 101:
      return LOG_STR("ZPersonal Emergency");
    case 102:
      return LOG_STR("ZFail to report in");
    case 110:
      return LOG_STR("ZFire");
    case 111:
      return LOG_STR("ZSmoke");
    case 112:
      return LOG_STR("ZCombustion");
    case 113:
      return LOG_STR("ZWater Flow");
    case 114:
      return LOG_STR("ZHeat");
    case 115:
      return LOG_STR("ZPull Station");
    case 116:
      return LOG_STR("ZDuct");
    case 117:
      return LOG_STR("ZFlame");
    case 118:
      return LOG_STR("ZNear Alarm");
    case 120:
      return LOG_STR("ZPanic");
    case 121:
      return LOG_STR("UDuress");
    case 122:
      return LOG_STR("ZSilent");
    case 123:
      return LOG_STR("ZAudible");
    case 124:
      return LOG_STR("ZDuress - Access granted");
    case 125:
      return LOG_STR("ZDuress - Egress granted");
    case 126:
      return LOG_STR("UHoldup suspicion print");
    case 127:
      return LOG_STR("URemote Silent Panic");
    case 129:
      return LOG_STR("ZPanic Verifier");
    case 130:
      return LOG_STR("ZBurglary");
    case 131:
      return LOG_STR("ZPerimeter");
    case 132:
      return LOG_STR("ZInterior");
    case 133:
      return LOG_STR("Z24 Hour (Safe)");
    case 134:
      return LOG_STR("ZEntry/Exit");
    case 135:
      return LOG_STR("ZDay/Night");
    case 136:
      return LOG_STR("ZOutdoor");
    case 137:
      return LOG_STR("ZTamper");
    case 138:
      return LOG_STR("ZNear alarm");
    case 139:
      return LOG_STR("ZIntrusion Verifier");
    case 140:
      return LOG_STR("ZGeneral Alarm");
    case 141:
      return LOG_STR("ZPolling loop open");
    case 142:
      return LOG_STR("ZPolling loop short");
    case 143:
      return LOG_STR("ZExpansion module failure");
    case 144:
      return LOG_STR("ZSensor tamper");
    case 145:
      return LOG_STR("ZExpansion module tamper");
    case 146:
      return LOG_STR("ZSilent Burglary");
    case 147:
      return LOG_STR("ZSensor Supervision Failure");
    case 150:
      return LOG_STR("Z24 Hour NonBurglary");
    case 151:
      return LOG_STR("ZGas detected");
    case 152:
      return LOG_STR("ZRefrigeration");
    case 153:
      return LOG_STR("ZLoss of heat");
    case 154:
      return LOG_STR("ZWater Leakage");
    case 155:
      return LOG_STR("ZFoil Break");
    case 156:
      return LOG_STR("ZDay Trouble");
    case 157:
      return LOG_STR("ZLow bottled gas level");
    case 158:
      return LOG_STR("ZHigh temp");
    case 159:
      return LOG_STR("ZLow temp");
    case 160:
      return LOG_STR("ZAwareness Zone Response");
    case 161:
      return LOG_STR("ZLoss of air flow");
    case 162:
      return LOG_STR("ZCarbon Monoxide detected");
    case 163:
      return LOG_STR("ZTank level");
    case 168:
      return LOG_STR("ZHigh Humidity");
    case 169:
      return LOG_STR("ZLow Humidity");
    case 200:
      return LOG_STR("ZFire Supervisory");
    case 201:
      return LOG_STR("ZLow water pressure");
    case 202:
      return LOG_STR("ZLow CO2");
    case 203:
      return LOG_STR("ZGate valve sensor");
    case 204:
      return LOG_STR("ZLow water level");
    case 205:
      return LOG_STR("ZPump activated");
    case 206:
      return LOG_STR("ZPump failure");
    case 300:
      return LOG_STR("ZSystem Trouble");
    case 301:
      return LOG_STR("ZAC Loss");
    case 302:
      return LOG_STR("ZLow system battery");
    case 303:
      return LOG_STR("ZRAM Checksum bad");
    case 304:
      return LOG_STR("ZROM checksum bad");
    case 305:
      return LOG_STR("ZSystem reset");
    case 306:
      return LOG_STR("ZPanel programming changed");
    case 307:
      return LOG_STR("ZSelftest failure");
    case 308:
      return LOG_STR("ZSystem shutdown");
    case 309:
      return LOG_STR("ZBattery test failure");
    case 310:
      return LOG_STR("ZGround fault");
    case 311:
      return LOG_STR("ZBattery Missing/Dead");
    case 312:
      return LOG_STR("ZPower Supply Overcurrent");
    case 313:
      return LOG_STR("UEngineer Reset");
    case 314:
      return LOG_STR("ZPrimary Power Supply Failure");
    case 315:
      return LOG_STR("ZSystem Trouble");
    case 316:
      return LOG_STR("ZSystem Tamper");
    case 317:
      return LOG_STR("ZControl Panel System Tamper");
    case 320:
      return LOG_STR("ZSounder/Relay");
    case 321:
      return LOG_STR("ZBell 1");
    case 322:
      return LOG_STR("ZBell 2");
    case 323:
      return LOG_STR("ZAlarm relay");
    case 324:
      return LOG_STR("ZTrouble relay");
    case 325:
      return LOG_STR("ZReversing relay");
    case 326:
      return LOG_STR("ZNotification Appliance Ckt. # 3");
    case 327:
      return LOG_STR("ZNotification Appliance Ckt. #4");
    case 330:
      return LOG_STR("ZSystem Peripheral trouble");
    case 331:
      return LOG_STR("ZPolling loop open");
    case 332:
      return LOG_STR("ZPolling loop short");
    case 333:
      return LOG_STR("ZExpansion module failure");
    case 334:
      return LOG_STR("ZRepeater failure");
    case 335:
      return LOG_STR("ZLocal printer out of paper");
    case 336:
      return LOG_STR("ZLocal printer failure");
    case 337:
      return LOG_STR("ZExp. Module DC Loss");
    case 338:
      return LOG_STR("ZExp. Module Low Batt.");
    case 339:
      return LOG_STR("ZExp. Module Reset");
    case 341:
      return LOG_STR("ZExp. Module Tamper");
    case 342:
      return LOG_STR("ZExp. Module AC Loss");
    case 343:
      return LOG_STR("ZExp. Module selftest fail");
    case 344:
      return LOG_STR("ZRF Receiver Jam Detect");
    case 345:
      return LOG_STR("ZAES Encryption disabled/ enabled");
    case 350:
      return LOG_STR("ZCommunication  trouble");
    case 351:
      return LOG_STR("ZTelco 1 fault");
    case 352:
      return LOG_STR("ZTelco 2 fault");
    case 353:
      return LOG_STR("ZLong Range Radio xmitter fault");
    case 354:
      return LOG_STR("ZFailure to communicate event");
    case 355:
      return LOG_STR("ZLoss of Radio supervision");
    case 356:
      return LOG_STR("ZLoss of central polling");
    case 357:
      return LOG_STR("ZLong Range Radio VSWR problem");
    case 358:
      return LOG_STR("ZPeriodic Comm Test Fail /Restore");
    case 359:
      return LOG_STR("Z");
    case 360:
      return LOG_STR("ZNew Registration");
    case 361:
      return LOG_STR("ZAuthorized  Substitution Registration");
    case 362:
      return LOG_STR("ZUnauthorized  Substitution Registration");
    case 365:
      return LOG_STR("ZModule Firmware Update Start/Finish");
    case 366:
      return LOG_STR("ZModule Firmware Update Failed");
    case 370:
      return LOG_STR("ZProtection loop");
    case 371:
      return LOG_STR("ZProtection loop open");
    case 372:
      return LOG_STR("ZProtection loop short");
    case 373:
      return LOG_STR("ZFire trouble");
    case 374:
      return LOG_STR("ZExit error alarm (zone)");
    case 375:
      return LOG_STR("ZPanic zone trouble");
    case 376:
      return LOG_STR("ZHoldup zone trouble");
    case 377:
      return LOG_STR("ZSwinger Trouble");
    case 378:
      return LOG_STR("ZCrosszone Trouble");
    case 380:
      return LOG_STR("ZSensor trouble");
    case 381:
      return LOG_STR("ZLoss of supervision  RF");
    case 382:
      return LOG_STR("ZLoss of supervision  RPM");
    case 383:
      return LOG_STR("ZSensor tamper");
    case 384:
      return LOG_STR("ZRF low battery");
    case 385:
      return LOG_STR("ZSmoke detector Hi sensitivity");
    case 386:
      return LOG_STR("ZSmoke detector Low sensitivity");
    case 387:
      return LOG_STR("ZIntrusion detector Hi sensitivity");
    case 388:
      return LOG_STR("ZIntrusion detector Low sensitivity");
    case 389:
      return LOG_STR("ZSensor selftest failure");
    case 391:
      return LOG_STR("ZSensor Watch trouble");
    case 392:
      return LOG_STR("ZDrift Compensation Error");
    case 393:
      return LOG_STR("ZMaintenance Alert");
    case 394:
      return LOG_STR("ZCO Detector needs replacement");
    case 400:
      return LOG_STR("UOpen/Close");
    case 401:
      return LOG_STR("UArmed AWAY");
    case 402:
      return LOG_STR("UGroup O/C");
    case 403:
      return LOG_STR("UAutomatic O/C");
    case 404:
      return LOG_STR("ULate to O/C (Note: use 453 or 454 instead )");
    case 405:
      return LOG_STR("UDeferred O/C (Obsolete do not use )");
    case 406:
      return LOG_STR("UCancel");
    case 407:
      return LOG_STR("URemote arm/disarm");
    case 408:
      return LOG_STR("UQuick arm");
    case 409:
      return LOG_STR("UKeyswitch O/C");
    case 411:
      return LOG_STR("UCallback request made");
    case 412:
      return LOG_STR("USuccessful  download/access");
    case 413:
      return LOG_STR("UUnsuccessful access");
    case 414:
      return LOG_STR("USystem shutdown command received");
    case 415:
      return LOG_STR("UDialer shutdown command received");
    case 416:
      return LOG_STR("ZSuccessful Upload");
    case 418:
      return LOG_STR("URemote Cancel");
    case 419:
      return LOG_STR("URemote Verify");
    case 421:
      return LOG_STR("UAccess denied");
    case 422:
      return LOG_STR("UAccess report by user");
    case 423:
      return LOG_STR("ZForced Access");
    case 424:
      return LOG_STR("UEgress Denied");
    case 425:
      return LOG_STR("UEgress Granted");
    case 426:
      return LOG_STR("ZAccess Door propped open");
    case 427:
      return LOG_STR("ZAccess point Door Status Monitor trouble");
    case 428:
      return LOG_STR("ZAccess point Request To Exit trouble");
    case 429:
      return LOG_STR("UAccess program mode entry");
    case 430:
      return LOG_STR("UAccess program mode exit");
    case 431:
      return LOG_STR("UAccess threat level change");
    case 432:
      return LOG_STR("ZAccess relay/trigger fail");
    case 433:
      return LOG_STR("ZAccess RTE shunt");
    case 434:
      return LOG_STR("ZAccess DSM shunt");
    case 435:
      return LOG_STR("USecond Person Access");
    case 436:
      return LOG_STR("UIrregular Access");
    case 441:
      return LOG_STR("UArmed STAY");
    case 442:
      return LOG_STR("UKeyswitch Armed STAY");
    case 443:
      return LOG_STR("UArmed with System Trouble Override");
    case 450:
      return LOG_STR("UException O/C");
    case 451:
      return LOG_STR("UEarly O/C");
    case 452:
      return LOG_STR("ULate O/C");
    case 453:
      return LOG_STR("UFailed to Open");
    case 454:
      return LOG_STR("UFailed to Close");
    case 455:
      return LOG_STR("UAutoarm Failed");
    case 456:
      return LOG_STR("UPartial Arm");
    case 457:
      return LOG_STR("UExit Error (user)");
    case 458:
      return LOG_STR("UUser on Premises");
    case 459:
      return LOG_STR("URecent Close");
    case 461:
      return LOG_STR("ZWrong Code Entry");
    case 462:
      return LOG_STR("ULegal Code Entry");
    case 463:
      return LOG_STR("URearm after Alarm");
    case 464:
      return LOG_STR("UAutoarm Time Extended");
    case 465:
      return LOG_STR("ZPanic Alarm Reset");
    case 466:
      return LOG_STR("UService On/Off Premises");
    case 501:
      return LOG_STR("ZAccess reader disable");
    case 520:
      return LOG_STR("ZSounder/Relay  Disable");
    case 521:
      return LOG_STR("ZBell 1 disable");
    case 522:
      return LOG_STR("ZBell 2 disable");
    case 523:
      return LOG_STR("ZAlarm relay disable");
    case 524:
      return LOG_STR("ZTrouble relay disable");
    case 525:
      return LOG_STR("ZReversing relay disable");
    case 526:
      return LOG_STR("ZNotification Appliance Ckt. # 3 disable");
    case 527:
      return LOG_STR("ZNotification Appliance Ckt. # 4 disable");
    case 531:
      return LOG_STR("ZModule Added");
    case 532:
      return LOG_STR("ZModule Removed");
    case 551:
      return LOG_STR("ZDialer disabled");
    case 552:
      return LOG_STR("ZRadio transmitter disabled");
    case 553:
      return LOG_STR("ZRemote  Upload/Download disabled");
    case 570:
      return LOG_STR("ZZone/Sensor bypass");
    case 571:
      return LOG_STR("ZFire bypass");
    case 572:
      return LOG_STR("Z24 Hour zone bypass");
    case 573:
      return LOG_STR("ZBurg. Bypass");
    case 574:
      return LOG_STR("UGroup bypass");
    case 575:
      return LOG_STR("ZSwinger bypass");
    case 576:
      return LOG_STR("ZAccess zone shunt");
    case 577:
      return LOG_STR("ZAccess point bypass");
    case 578:
      return LOG_STR("ZVault Bypass");
    case 579:
      return LOG_STR("ZVent Zone Bypass");
    case 601:
      return LOG_STR("ZManual trigger test report");
    case 602:
      return LOG_STR("ZPeriodic test report");
    case 603:
      return LOG_STR("ZPeriodic RF transmission");
    case 604:
      return LOG_STR("UFire test");
    case 605:
      return LOG_STR("ZStatus report to follow");
    case 606:
      return LOG_STR("ZListenin to follow");
    case 607:
      return LOG_STR("UWalk test mode");
    case 608:
      return LOG_STR("ZPeriodic test  System Trouble Present");
    case 609:
      return LOG_STR("ZVideo Xmitter active");
    case 611:
      return LOG_STR("ZPoint tested OK");
    case 612:
      return LOG_STR("ZPoint not tested");
    case 613:
      return LOG_STR("ZIntrusion Zone Walk Tested");
    case 614:
      return LOG_STR("ZFire Zone Walk Tested");
    case 615:
      return LOG_STR("ZPanic Zone Walk Tested");
    case 616:
      return LOG_STR("ZService Request");
    case 621:
      return LOG_STR("ZEvent Log reset");
    case 622:
      return LOG_STR("ZEvent Log 50% full");
    case 623:
      return LOG_STR("ZEvent Log 90% full");
    case 624:
      return LOG_STR("ZEvent Log overflow");
    case 625:
      return LOG_STR("UTime/Date reset");
    case 626:
      return LOG_STR("ZTime/Date inaccurate");
    case 627:
      return LOG_STR("ZProgram mode entry");
    case 628:
      return LOG_STR("ZProgram mode exit");
    case 629:
      return LOG_STR("Z32 Hour Event log marker");
    case 630:
      return LOG_STR("ZSchedule change");
    case 631:
      return LOG_STR("ZException schedule change");
    case 632:
      return LOG_STR("ZAccess schedule change");
    case 641:
      return LOG_STR("ZSenior Watch Trouble");
    case 642:
      return LOG_STR("ULatchkey Supervision");
    case 643:
      return LOG_STR("ZRestricted Door Opened");
    case 645:
      return LOG_STR("ZHelp Arrived");
    case 646:
      return LOG_STR("ZAddition Help Needed");
    case 647:
      return LOG_STR("ZAddition Help Cancel");
    case 651:
      return LOG_STR("ZReserved for Ademco Use");
    case 652:
      return LOG_STR("UReserved for Ademco Use");
    case 653:
      return LOG_STR("UReserved for Ademco Use");
    case 654:
      return LOG_STR("ZSystem Inactivity");
    case 655:
      return LOG_STR("UUser Code X modified by Installer");
    case 703:
      return LOG_STR("ZAuxiliary #3");
    case 704:
      return LOG_STR("ZInstaller Test");
    case 750 ... 789:
      return LOG_STR("ZUser Assigned");
    case 796:
      return LOG_STR("ZUnable to output signal (Derived Channel)");
    case 798:
      return LOG_STR("ZSTU Controller down (Derived Channel)");
    case 900:
      return LOG_STR("ZDownload Abort");
    case 901:
      return LOG_STR("ZDownload Start/End");
    case 902:
      return LOG_STR("ZDownload Interrupted");
    case 903:
      return LOG_STR("ZDevice Flash Update Started/ Completed");
    case 904:
      return LOG_STR("ZDevice Flash Update Failed");
    case 910:
      return LOG_STR("ZAutoclose with Bypass");
    case 911:
      return LOG_STR("ZBypass Closing");
    case 912:
      return LOG_STR("ZFire Alarm Silence");
    case 913:
      return LOG_STR("USupervisory Point test Start/End");
    case 914:
      return LOG_STR("UHoldup test Start/End");
    case 915:
      return LOG_STR("UBurg. Test Print Start/End");
    case 916:
      return LOG_STR("USupervisory Test Print Start/End");
    case 917:
      return LOG_STR("ZBurg. Diagnostics Start/End");
    case 918:
      return LOG_STR("ZFire Diagnostics Start/End");
    case 919:
      return LOG_STR("ZUntyped diagnostics");
    case 920:
      return LOG_STR("UTrouble Closing (closed with burg. during exit)");
    case 921:
      return LOG_STR("UAccess Denied Code Unknown");
    case 922:
      return LOG_STR("ZSupervisory Point Alarm");
    case 923:
      return LOG_STR("ZSupervisory Point Bypass");
    case 924:
      return LOG_STR("ZSupervisory Point Trouble");
    case 925:
      return LOG_STR("ZHoldup Point Bypass");
    case 926:
      return LOG_STR("ZAC Failure for 4 hours");
    case 927:
      return LOG_STR("ZOutput Trouble");
    case 928:
      return LOG_STR("UUser code for event");
    case 929:
      return LOG_STR("ULogoff");
    case 954:
      return LOG_STR("ZCS Connection Failure");
    case 961:
      return LOG_STR("ZRcvr Database Connection Fail/Restore");
    case 962:
      return LOG_STR("ZLicense Expiration Notify");
    case 999:
      return LOG_STR("Z1 and 1/3 Day No Read Log");
    default:
      return LOG_STR("ZUnknown");
  }
}

}  // namespace alarm_panel
}  // namespace esphome

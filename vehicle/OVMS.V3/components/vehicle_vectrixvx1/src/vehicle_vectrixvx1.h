/*
;    Project:       Open Vehicle Monitor System
;    Date:          14th March 2017
;
;    Changes:
;    1.0  Initial release
;
;    (C) 2011       Michael Stegen / Stegen Electronics
;    (C) 2011-2017  Mark Webb-Johnson
;    (C) 2011        Sonny Chen @ EPRO/DX
;
; Permission is hereby granted, free of charge, to any person obtaining a copy
; of this software and associated documentation files (the "Software"), to deal
; in the Software without restriction, including without limitation the rights
; to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
; copies of the Software, and to permit persons to whom the Software is
; furnished to do so, subject to the following conditions:
;
; The above copyright notice and this permission notice shall be included in
; all copies or substantial portions of the Software.
;
; THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
; IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
; FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
; AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
; LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
; OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
; THE SOFTWARE.
*/

#ifndef __VEHICLE_VECTRIXVX1_H__
#define __VEHICLE_VECTRIXVX1_H__

#include "can.h"
#include "vehicle.h"

#include "ovms_log.h"
#include "ovms_config.h"
#include "ovms_metrics.h"
#include "ovms_command.h"
#ifdef CONFIG_OVMS_COMP_WEBSERVER
 #include "ovms_webserver.h"
#endif

#include "vv_types.h"
#include "vv_battmon.h"

using namespace std;

class OvmsVehicleVectrixVX1: public OvmsVehicle
  {

  public:
    OvmsVehicleVectrixVX1();
    ~OvmsVehicleVectrixVX1();
    static OvmsVehicleVectrixVX1* GetInstance(OvmsWriter* writer=NULL);
    virtual const char* VehicleShortName();


  // --------------------------------------------------------------------------
  // Framework integration
  //

  public:
    void IncomingFrameCan1(CAN_frame_t* p_frame);
    void IncomingFrameCan2(CAN_frame_t* p_frame);
    void UpdateReverseIndicator(uint8_t byte0, bool sa0);

  public:
    virtual vehicle_command_t CommandStartBalance();
    virtual vehicle_command_t CommandStopBalance();


  protected:
    static size_t m_modifier;
    OvmsMetricString *m_version;
    virtual void Ticker10(uint32_t ticker);
    virtual void ConfigChanged(OvmsConfigParam* param);
    void SendRequestInfoBmsOne();
    void SendRequestInfoBmsTwo();
    bool m_cfg_jkbms = false; // true: JK BMS feeds v.b.* cells/temps (default: OEM BMS)

  // --------------------------------------------------------------------------
  // General status
  //

  public:
    //vehicle_command_t CommandStat(int verbosity, OvmsWriter* writer);

  protected:
    // Car + charge status from CAN:
    #define CAN_STATUS_BRAKE_R      0x01        //  bit 0 = 0x01: 1 = Front/right brake presse
    #define CAN_STATUS_BRAKE_L      0x04        //  bit 2 = 0x04: 1 = Rear/Left brake presse
    #define CAN_STATUS_KILLSWITCHON 0x10        //  bit 4 = 0x10: 1 = Kill Switch On (0 = Off)
    #define CAN_STATUS_SEATTRUNK    0x20        //  bit 5 = 0x20: 1 = Seat Trunk Open (O = closed)
    #define CAN_STATUS_SIDESTAND    0x40        //  bit 6 = 0x40: 1 = Side Stand down
    #define CAN_STATUS_MODE_D       0x02        //  bit 1 = 0x02: 1 = Forward mode "D"
    #define CAN_STATUS_MODE_R       0xC0        //  bit 7&6 = 0xC0: 1 = Reverse Indicator "R"
    #define CAN_STATUS_REGEN_L      0x01        //  bit 0 = 0x01: 1 = Brake light when regen
    #define CAN_STATUS_MODE         0x06        //  mask
    #define CAN_STATUS_READY        0x0C        //  bit 1&0 = 0x03: 1 = "Ready" light = Kill Switch ON (Ignition)
    #define CAN_STATUS_GO           0x0C        //  bit 3&2 = 0x0C: 1 = "GO" light = Motor ON (Ignition)
    #define CAN_STATUS_KEYON        0x30        //  bit 5&4 = 0x30: 1 = Power Enable
    #define CAN_STATUS_CHARGING     0x1F        //  byte 7 = 0x1F: 0 != Charging
    #define CAN_STATUS_OFFLINE      0x40        //  bit 6 = 0x40: 1 = Switch-ON/-OFF phase / 0 = normal operation
    #define CAN_STATUS_ONLINE       0x80        //  bit 7 = 0x80: 1 = CAN-Bus online (test flag to detect offline)


    int cfg_suffsoc = 0;                            // Configured sufficient SOC
    int cfg_suffrange = 0;                          // Configured sufficient range

    int vx1_chargeduration = 0;           // charge duration in seconds


    unsigned int vx1_speed = 0;                   // current speed in 1/100 km/h
    unsigned int vx1_dist = 0;                    // cyclic distance counter in 1/10 m = 10 cm

    // Accelerator pedal & kickdown detection:

    // Gear / regen detection (see 0x00F00300 and 0x00FF05xx in vv_can.cpp):
    bool m_r_active = false;       // "R" indicator ON/flashing (PGN FF05 byte 0 bits 7:6)
    bool m_r_sa0_seen = false;     // 0x00FF0500 (spec SA) has been received
    bool m_r_works = false;        // true once "R" has been seen active: then it is trusted alone
    bool m_regen_active = false;   // regen braking (grip reversed while moving, not reverse gear)

    volatile UINT8 vx1_accel_pedal;           // accelerator pedal (running avg for 2 samples = 200 ms)
    volatile UINT8 vx1_kickdown_level;        // kickdown detection & pedal max level
    UINT8 vx1_kickdown_hold;                  // kickdown hold countdown (1/10 seconds)
    #define VX1_KICKDOWN_HOLDTIME 50          // kickdown hold time (1/10 seconds)

  protected:
    unsigned int vx1_notifications = 0;
    void RequestNotify(unsigned int which);
    void DoNotify();





  // --------------------------------------------------------------------------
  // Extra read-only metrics (vv_metrics.cpp), custom ones in the xvv.* namespace
  //

  protected:
    void InitChargeMetrics();
    void InitBikeMetrics();
    void InitControllerMetrics();
    void InitHealthMetrics();
    float m_cfg_cap_nom_ah = 0;      // config xvv cap_nom_ah: nominal pack capacity (Ah), 0 = v.b.soh not computed
    void NotifyChargeDone() override;
    static std::string ChargeEndText(uint8_t code);
    void UpdateChargeEndReason(uint8_t cp_cc_code, uint8_t cc_cv_code);

    float m_ah_last = -1;            // last "Ah this charge" value (charger), -1 = none yet
    float m_charge_wh = 0;           // energy of the running charge, integrated (Wh)

    // charge
    OvmsMetricBool*   m_c_active;          // xvv.c.active        FF0A4C b1 bit 0
    OvmsMetricString* m_c_mode;            // xvv.c.mode          FF0A4C b1 bits 3:1
    OvmsMetricFloat*  m_c_current_li;      // xvv.c.current.li    FF0A4C b5:4 * 0.1 A
    OvmsMetricFloat*  m_c_volt_filt;       // xvv.c.voltage.filt  FF0A4C b3 V
    OvmsMetricFloat*  m_c_ah;              // xvv.c.ah            FEE14C b4 * 0.25 Ah
    OvmsMetricString* m_c_end_reason;      // xvv.c.end.reason    FEE14C b6/b7
    OvmsMetricString* m_c_end_raw;         // xvv.c.end.raw

    // bike state
    OvmsMetricBool*   m_e_brake_front;     // xvv.e.brake.front   F003 b3 bit 0
    OvmsMetricBool*   m_e_brake_rear;      // xvv.e.brake.rear    F003 b3 bit 2
    OvmsMetricBool*   m_e_killswitch;      // xvv.e.killswitch    F003 b3 bit 4
    OvmsMetricBool*   m_e_seat;            // xvv.e.seat          F003 b3 bit 5
    OvmsMetricBool*   m_e_sidestand;       // xvv.e.sidestand     F003 b3 bit 6
    OvmsMetricBool*   m_e_turn_left;       // xvv.e.turn.left     FF0F00 b0 bits 1:0
    OvmsMetricBool*   m_e_turn_right;      // xvv.e.turn.right    FF0F00 b1 bits 5:4
    OvmsMetricBool*   m_e_poslight;        // xvv.e.poslight      FF0F00 b0 bits 3:2
    OvmsMetricBool*   m_e_beam_dipped;     // xvv.e.beam.dipped   FF0F00 b0 bits 7:6
    OvmsMetricBool*   m_e_beam_main;       // xvv.e.beam.main     FF0F00 b1 bits 1:0

    // controller
    OvmsMetricInt*    m_mc_cap1;           // xvv.mc.cap1         FF05 b4 degC
    OvmsMetricInt*    m_mc_cap2;           // xvv.mc.cap2         FF05 b5 degC
    OvmsMetricInt*    m_mc_cap3;           // xvv.mc.cap3         FF05 b6 degC
    OvmsMetricFloat*  m_mc_phase_a;        // xvv.mc.phase.current FEF1 b5:4 * 0.478 A
    OvmsMetricFloat*  m_mc_phase_max_a;    // xvv.mc.phase.max    FEF5 b7:6 * 0.478 A
    OvmsMetricFloat*  m_mc_bus_max_a;      // xvv.mc.bus.max      FEF5 b0 A
    OvmsMetricFloat*  m_mc_tf;             // xvv.mc.torque.factor        FEF5 b5 * 100/64 %
    OvmsMetricFloat*  m_mc_tf_batt;        // xvv.mc.torque.factor.batt   FEF5 b1
    OvmsMetricFloat*  m_mc_tf_motor;       // xvv.mc.torque.factor.motor  FEF5 b2
    OvmsMetricFloat*  m_mc_tf_cap;         // xvv.mc.torque.factor.cap    FEF5 b3
    OvmsMetricFloat*  m_mc_tf_heatsink;    // xvv.mc.torque.factor.heatsink FEF5 b4
    OvmsMetricBool*   m_mc_derating;       // xvv.mc.derating     torque factor < 100 %

    // battery health
    OvmsMetricInt*    m_c_cycles_opp;      // xvv.c.cycles.opp    FEF84C b1:0
    OvmsMetricInt*    m_c_cycles_deep;     // xvv.c.cycles.deep   FEF84C b3:2
    OvmsMetricFloat*  m_b_km_life;         // xvv.b.km.life       FEF94C b7:6
    OvmsMetricFloat*  m_b_disch_km;        // xvv.b.discharge.km  FEF94C b0
    OvmsMetricFloat*  m_b_disch_ah;        // xvv.b.discharge.ah  FEF94C b1
    OvmsMetricFloat*  m_b_kmah_avg;        // xvv.b.kmah.avg      FEF94C b2 * 0.1
    OvmsMetricFloat*  m_b_kmah_life;       // xvv.b.kmah.life     FEF94C b3 * 0.1
    OvmsMetricFloat*  m_b_kmah_window;     // xvv.b.kmah.window   FEE24C b0 * 0.1


  // --------------------------------------------------------------------------
  // Webserver subsystem
  //  - implementation: vv_web.(h,cpp)
  //

#ifdef CONFIG_OVMS_COMP_WEBSERVER
  public:
    void WebInit();
    static void WebPowerMon(PageEntry_t& p, PageContext_t& c);
    //static void WebCfgFeatures(PageEntry_t& p, PageContext_t& c);
    //static void WebCfgBattery(PageEntry_t& p, PageContext_t& c);
    void WebDeInit();
    void GetDashboardConfig(DashboardConfig& cfg);
#endif // CONFIG_OVMS_COMP_WEBSERVER

  protected:

    char m_vin[18];
    char m_type[5];


    // --------------------------------------------------------------------------
    // Vectrix battery monitoring subsystem
    //  - implementation: vv_battmon.(h,cpp)
    //

    public:
      void BatteryInit();
      void BatteryReset();

    protected:

      #define BATT_CELLS      37
      battery_cell jkbms_cell[BATT_CELLS];

  };

#endif //#ifndef __VEHICLE_VECTRIXVX1_H__

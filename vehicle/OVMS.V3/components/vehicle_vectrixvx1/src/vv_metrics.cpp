/*
;    Project:       Open Vehicle Monitor System
;
;    Vectrix VX1: extra read-only metrics decoded from the existing CAN frames
;    (charger, bike state, motor controller, battery health).
;    Custom metrics use the xvv.* namespace, standard v.* metrics are
;    preferred whenever one fits.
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


#include "ovms_log.h"
#include <stdio.h>
#include <string>
#include "metrics_standard.h"
#include "ovms_metrics.h"
#include "ovms_notify.h"
#include "string_writer.h"

#include "vehicle_vectrixvx1.h"

/**
 * Charge metrics: xvv.c.* plus the standard v.c.temp / v.c.power / v.c.kwh
 */
void OvmsVehicleVectrixVX1::InitChargeMetrics()
{
  m_c_active     = MyMetrics.InitBool("xvv.c.active", SM_STALE_MID, false);
  m_c_mode       = MyMetrics.InitString("xvv.c.mode", SM_STALE_MID, "");
  m_c_current_li = MyMetrics.InitFloat("xvv.c.current.li", SM_STALE_MID, 0, Amps);
  m_c_volt_filt  = MyMetrics.InitFloat("xvv.c.voltage.filt", SM_STALE_MID, 0, Volts);
  m_c_ah         = MyMetrics.InitFloat("xvv.c.ah", SM_STALE_MID, 0, AmpHours);
  m_c_end_reason = MyMetrics.InitString("xvv.c.end.reason", SM_STALE_NONE, "");
  m_c_end_raw    = MyMetrics.InitString("xvv.c.end.raw", SM_STALE_NONE, "");
}

/**
 * Bike state metrics: xvv.e.* plus standard v.e.headlights
 */
void OvmsVehicleVectrixVX1::InitBikeMetrics()
{
  m_e_brake_front = MyMetrics.InitBool("xvv.e.brake.front", SM_STALE_MID, false);
  m_e_brake_rear  = MyMetrics.InitBool("xvv.e.brake.rear", SM_STALE_MID, false);
  m_e_killswitch  = MyMetrics.InitBool("xvv.e.killswitch", SM_STALE_MID, false);
  m_e_seat        = MyMetrics.InitBool("xvv.e.seat", SM_STALE_MID, false);
  m_e_sidestand   = MyMetrics.InitBool("xvv.e.sidestand", SM_STALE_MID, false);
  m_e_turn_left   = MyMetrics.InitBool("xvv.e.turn.left", SM_STALE_MID, false);
  m_e_turn_right  = MyMetrics.InitBool("xvv.e.turn.right", SM_STALE_MID, false);
  m_e_poslight    = MyMetrics.InitBool("xvv.e.poslight", SM_STALE_MID, false);
  m_e_beam_dipped = MyMetrics.InitBool("xvv.e.beam.dipped", SM_STALE_MID, false);
  m_e_beam_main   = MyMetrics.InitBool("xvv.e.beam.main", SM_STALE_MID, false);
}

/**
 * Motor controller metrics: xvv.mc.*
 */
void OvmsVehicleVectrixVX1::InitControllerMetrics()
{
  m_mc_cap1        = MyMetrics.InitInt("xvv.mc.cap1", SM_STALE_MID, 0, Celcius);
  m_mc_cap2        = MyMetrics.InitInt("xvv.mc.cap2", SM_STALE_MID, 0, Celcius);
  m_mc_cap3        = MyMetrics.InitInt("xvv.mc.cap3", SM_STALE_MID, 0, Celcius);
  m_mc_phase_a     = MyMetrics.InitFloat("xvv.mc.phase.current", SM_STALE_MID, 0, Amps);
  m_mc_phase_max_a = MyMetrics.InitFloat("xvv.mc.phase.max", SM_STALE_MID, 0, Amps);
  m_mc_bus_max_a   = MyMetrics.InitFloat("xvv.mc.bus.max", SM_STALE_MID, 0, Amps);
  m_mc_tf          = MyMetrics.InitFloat("xvv.mc.torque.factor", SM_STALE_MID, 0, Percentage);
  m_mc_tf_batt     = MyMetrics.InitFloat("xvv.mc.torque.factor.batt", SM_STALE_MID, 0, Percentage);
  m_mc_tf_motor    = MyMetrics.InitFloat("xvv.mc.torque.factor.motor", SM_STALE_MID, 0, Percentage);
  m_mc_tf_cap      = MyMetrics.InitFloat("xvv.mc.torque.factor.cap", SM_STALE_MID, 0, Percentage);
  m_mc_tf_heatsink = MyMetrics.InitFloat("xvv.mc.torque.factor.heatsink", SM_STALE_MID, 0, Percentage);
  m_mc_derating    = MyMetrics.InitBool("xvv.mc.derating", SM_STALE_MID, false);
}

/**
 * Battery health metrics: charger lifetime counters, consumption
 */
void OvmsVehicleVectrixVX1::InitHealthMetrics()
{
  m_c_cycles_opp   = MyMetrics.InitInt("xvv.c.cycles.opp", SM_STALE_NONE, 0);
  m_c_cycles_deep  = MyMetrics.InitInt("xvv.c.cycles.deep", SM_STALE_NONE, 0);
  m_b_km_life      = MyMetrics.InitFloat("xvv.b.km.life", SM_STALE_NONE, 0, Kilometers);
  m_b_disch_km     = MyMetrics.InitFloat("xvv.b.discharge.km", SM_STALE_NONE, 0, Kilometers);
  m_b_disch_ah     = MyMetrics.InitFloat("xvv.b.discharge.ah", SM_STALE_NONE, 0, AmpHours);
  m_b_kmah_avg     = MyMetrics.InitFloat("xvv.b.kmah.avg", SM_STALE_NONE, 0);
  m_b_kmah_life    = MyMetrics.InitFloat("xvv.b.kmah.life", SM_STALE_NONE, 0);
  m_b_kmah_window  = MyMetrics.InitFloat("xvv.b.kmah.window", SM_STALE_NONE, 0);
}

/**
 * Plain text for a charger end-of-charge code.
 *
 * Two encodings exist in the documentation and cannot be told apart for
 * sure:
 *  - sheet "Charger Codes": numeric codes 0x10..0x52 (mode + cause),
 *    which looks like the lithium charger;
 *  - PGN FEE1 (bytes 6,7): ASCII letters A, H, V, T, D.
 * Both are decoded; the two codes that collide ('A' = 0x41, 'D' = 0x44) show
 * both meanings.
 */
std::string OvmsVehicleVectrixVX1::ChargeEndText(uint8_t code)
{
  switch (code) {
    case 0x00: return "";
    case 0x10: return "CC: time limit";
    case 0x11: return "CC: amp-hour limit";
    case 0x20: return "CV: time limit";
    case 0x21: return "CV: amp-hour limit";
    case 0x22: return "CV: bus voltage > 142.08 V";
    case 0x30: return "EQ: time limit";
    case 0x31: return "EQ: finished normally";
    case 0x32: return "EQ: cell voltage > 3.85 V";
    case 0x40: return "no output";
    case 0x41: return "low bus voltage (or ASCII 'A': amp-hour limit)";
    case 0x42: return "unplugged from CC";
    case 0x43: return "unplugged from CV";
    case 0x44: return "unplugged from EQ (or ASCII 'D': dT/dt)";
    case 0x45: return "no BMS and bus voltage > 136 V";
    case 0x46: return "charger end voltage >= 145 V (BMS sends bad data)";
    case 'H':  return "time limit";
    case 'V':  return "cut-off voltage";
    case 'T':  return "high temperature";
    default:
      {
      char buf[40];
      snprintf(buf, sizeof(buf), "unknown code 0x%02X", code);
      return buf;
      }
  }
}

/**
 * End-of-charge reason from PGN FEE1: byte 6 = "CP (NiMh) or CC (Li) mode
 * end reason", byte 7 = "CC (NiMh) or CV (Li) mode end reason".
 */
void OvmsVehicleVectrixVX1::UpdateChargeEndReason(uint8_t b6, uint8_t b7)
{
  char raw[24];
  snprintf(raw, sizeof(raw), "0x%02X 0x%02X", b6, b7);

  std::string text;
  if (b6) text += "[CC] " + ChargeEndText(b6);
  if (b7) text += std::string(text.empty() ? "" : "; ") + "[CV] " + ChargeEndText(b7);
  if (text.empty()) text = "none";

  m_c_end_raw->SetValue(raw);
  m_c_end_reason->SetValue(text);
}

/**
 * Charge done: standard notification, completed with the end reason and the
 * energy of the charge.
 */
void OvmsVehicleVectrixVX1::NotifyChargeDone()
{
  StringWriter buf(300);
  CommandStat(COMMAND_RESULT_NORMAL, &buf);
  buf.printf("\nCharge: %.1f Ah, %.2f kWh\nEnd reason: %s",
    m_c_ah->AsFloat(), StdMetrics.ms_v_charge_kwh->AsFloat(),
    m_c_end_reason->AsString().c_str());
  MyNotify.NotifyString("info", "charge.done", buf.c_str());
}

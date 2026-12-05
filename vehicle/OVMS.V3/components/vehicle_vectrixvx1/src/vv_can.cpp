/**
 * Project:      Open Vehicle Monitor System
 * Module:       Renault Twizy: low level CAN communication
 *
 * (c) 2017  Michael Balzer <dexter@dexters-web.de>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

//#include "ovms_log.h"
static const char *TAG = "v-vectrixvx1";

#include "metrics_standard.h"
#include "ovms_command.h"
#include "ovms_config.h"
#include "ovms_events.h"
#include "ovms_metrics.h"
#include "ovms_notify.h"
#include "pcp.h"
#include <iomanip>
#include <stdio.h>
#include <string>

#include "vehicle_vectrixvx1.h"

using namespace std;

// CAN buffer access macros: b=byte# 0..7 / n=nibble# 0..15
#define CAN_BYTE(b) can_databuffer[b]
#define CAN_UINT(b) (((UINT)CAN_BYTE(b) << 8) | CAN_BYTE(b + 1))
#define CAN_UINTL(b) (((UINT)CAN_BYTE(b + 1) << 8) | CAN_BYTE(b))
#define CAN_UINT24(b)                                                          \
  (((UINT32)CAN_BYTE(b) << 16) | ((UINT)CAN_BYTE(b + 1) << 8) | CAN_BYTE(b + 2))
#define CAN_UINT32(b)                                                          \
  (((UINT32)CAN_BYTE(b) << 24) | ((UINT32)CAN_BYTE(b + 1) << 16) |             \
   ((UINT)CAN_BYTE(b + 2) << 8) | CAN_BYTE(b + 3))
#define CAN_UINT32L(b)                                                          \
     (((UINT32)CAN_BYTE(b + 3) << 24) | ((UINT32)CAN_BYTE(b + 2) << 16) |             \
      ((UINT)CAN_BYTE(b + 1) << 8) | CAN_BYTE(b))
#define CAN_NIBL(b) (can_databuffer[b] & 0x0f)
#define CAN_NIBH(b) (can_databuffer[b] >> 4)
#define CAN_NIB(n) (((n)&1) ? CAN_NIBL((n) >> 1) : CAN_NIBH((n) >> 1))

/**
 * "R" indicator (reverse): 2 bit field, 00 off / 01 on / 10 flashing / 11 n.u.
 */
void OvmsVehicleVectrixVX1::UpdateReverseIndicator(uint8_t byte0, bool sa0) {
  // If the SA 0x00 frame is present, it is the only source (otherwise the
  // same bits of 0x00FF0505 would overwrite it every 100 ms).
  if (sa0)
    m_r_sa0_seen = true;
  else if (m_r_sa0_seen)
    return;
  uint8_t r = (byte0 >> 6) & 0x03;
  m_r_active = (r == 0x01 || r == 0x02);
  if (m_r_active)
    m_r_works = true;
}

/**
 * Asynchronous CAN RX handler
 */

void OvmsVehicleVectrixVX1::IncomingFrameCan1(CAN_frame_t *p_frame) {
  unsigned int u;
  signed int recd;
  unsigned int BusVoltage;

  uint8_t *can_databuffer = p_frame->data.u8;

  switch (p_frame->MsgID) {

  case 0x18FEE017: // Odometer + Trip A from Instrument Cluster
  {
    // *** ODOMETER ***
    StandardMetrics.ms_v_pos_odometer->SetValue((float)CAN_UINT32L(4) * 0.05);
    // Trip A = km driven since the last reset of the trip counter (confirmed
    // by the owner). Bytes 1,0 (little endian, 16 bit): the spec does not
    // describe this field; the odometer scale of 0.05 km/bit is assumed. At
    // 0.05 km/bit the counter wraps at 3276.75 km, which is plausible for a
    // resettable trip meter. To be checked on the bike (compare with the
    // instrument cluster trip A).
    StandardMetrics.ms_v_pos_trip->SetValue((float)CAN_UINTL(0) * 0.05);
    break;
  }

  case 0x00FEF106:
  {
    // Charging Mode
    // Mesured Motor Controller voltage used
    // StdMetrics.ms_v_bat_voltage->SetValue((float) (CAN_BYTE(6) > 0), Volts);
    // // Volts
    break;
  }

  case 0x00EEE005: // Motor Controller AmpSeconds, Ah Mesured since Vehicle On
  {
    // Spec: bytes 3..0 = signed 32 bit "Amp Seconds", 3.2744E-5 A*s/bit,
    //       (-) = battery discharge. Convert A*s -> Ah (/3600) so that
    //       v.b.coulomb.recd [Ah] and v.b.energy.recd [kWh] have the same
    //       scale as the "used" values (they were 3600x too large).
    // Bytes 5,4 = "Measured Amp Hrs", 1 Ah/bit, 15..35 Ah, sent one-shot at
    // power-up (spec PGN EEE0, SA 0x05): a measured battery capacity, so it
    // is published as v.b.cac below. The 'used' values further down still
    // read the same bytes as before (left unchanged, to be reviewed: a
    // capacity is not an amount of charge used).
    recd = (signed int)CAN_UINT32L(0);
    BusVoltage = CAN_BYTE(6);
    float recd_ah = (float)recd * 0.000032744f / 3600.0f;
    StandardMetrics.ms_v_bat_energy_recd->SetValue(recd_ah * BusVoltage / 1000);
    StandardMetrics.ms_v_bat_energy_used->SetValue((float)CAN_UINTL(4) * BusVoltage / 1000);
    StandardMetrics.ms_v_bat_coulomb_recd->SetValue(recd_ah);
    {
      unsigned int cap_ah = CAN_UINTL(4);
      if (cap_ah != 0 && cap_ah != 0xFFFF)
        {
        StandardMetrics.ms_v_bat_cac->SetValue((float)cap_ah, AmpHours);
        // v.b.soh only if the nominal pack capacity is configured
        // (config xvv cap_nom_ah, in Ah): measured / nominal.
        if (m_cfg_cap_nom_ah > 0)
          StandardMetrics.ms_v_bat_soh->SetValue((float)cap_ah * 100.0f / m_cfg_cap_nom_ah, Percentage);
        }
    }
    StandardMetrics.ms_v_bat_coulomb_used->SetValue((float)CAN_UINTL(4));
    break;
  }

  case 0x00FF0505: // Motor Controller indicator, temparature
  {
    // Regen:
    // StdMetrics.ms_v_pos_speed->SetValue((double) ((CAN_BYTE(2) << 8) +
    // CAN_BYTE(1)) * 0.00390625, Kph); // kph
    // Motor Controller Temperature
    // ?????_mc_temp->SetValue((float) (CAN_BYTE(3) > 0), Celcius); // Deg C
    // Motor controller Capacitor Temperature
    // ?????_mc_cap1temp->SetValue((float) (CAN_BYTE(4) > 0), Celcius); // Deg C
    // ?????_mc_cap2temp->SetValue((float) (CAN_BYTE(5) > 0), Celcius); // Deg C
    // ?????_mc_cap3temp->SetValue((float) (CAN_BYTE(6) > 0), Celcius); // Deg C

    // Status GO, Ready, VPE Indicator Byte 0
    // m_v_env_readyindic->SetValue((CAN_BYTE(0) & 0x01) > 0);//Byte 0 - Bit 0 -
    // Ready
    // m_v_env_goindic->SetValue((CAN_BYTE(0) & 0x04) > 0);		//Byte 0 - Bit 2 -
    // Go m_v_env_vpeindic->SetValue((CAN_BYTE(0) & 0x10) > 0);	//Byte 0 - Bit 4
    // - VPE

    // Byte 0 (2 bit fields, 00=off 01=on 10=flashing):
    //   bits 1:0 Ready indicator, bits 3:2 Go indicator, bits 5:4 power enable (key on)
    // v.e.on = vehicle ready to move (owner's definition): Ready indicator ON
    // and Go indicator ON, both steady (01), not flashing (10).
    // (Go = motor ON. Power enable, bits 5:4, only follows the key and does
    // not mean the bike can move.) It was previously decoded from the IC clock
    // frame 0x18FEE617, where byte 0 is the clock hour, so v.e.on was
    // meaningless.
    bool ready = (CAN_BYTE(0) & 0x03) == 0x01;
    bool go    = ((CAN_BYTE(0) >> 2) & 0x03) == 0x01;
    StandardMetrics.ms_v_env_on->SetValue(ready && go);

    // "R" reverse indicator: bits 7:6 of byte 0 (on or flashing). The spec
    // lists it under SA 0x00 (0x00FF0500, handled below); it is also read
    // here in case the controller (SA 0x05) sends it in the same byte.
    UpdateReverseIndicator(CAN_BYTE(0), false);

    StandardMetrics.ms_v_inv_temp->SetValue((int)CAN_BYTE(3));
    // The spec has no motor temperature. Byte 4 is "CAP1 Temperature" (a
    // controller capacitor); it is kept in v.m.temp as the closest available
    // value. All three capacitor temperatures are also exposed as xvv.mc.cap1..3.
    StandardMetrics.ms_v_mot_temp->SetValue((int)CAN_BYTE(4));
    m_mc_cap1->SetValue((int)CAN_BYTE(4), Celcius);
    m_mc_cap2->SetValue((int)CAN_BYTE(5), Celcius);
    m_mc_cap3->SetValue((int)CAN_BYTE(6), Celcius);
    break;
  }

  case 0x00FF0500: // "R" reverse indicator (spec: SA 0x00)
  {
    UpdateReverseIndicator(CAN_BYTE(0), true);
    break;
  }

  case 0x00FF0F00: // Instrument cluster telltales (PGN FF0F, SA 0x00)
  {
    // 2 bit fields: 00 off, 01 on, 10 flashing, 11 not used. "Active" = on or
    // flashing (a blinker is on half of the time). The SA/priority of this
    // frame is assumed to be 0x00FF0F00 like the other ICM frame 0x00F00300.
    auto active = [](uint8_t v) { return v == 0x01 || v == 0x02; };
    bool left    = active(CAN_BYTE(0) & 0x03);
    bool pos     = active((CAN_BYTE(0) >> 2) & 0x03);
    bool dipped  = active((CAN_BYTE(0) >> 6) & 0x03);
    bool mainbm  = active(CAN_BYTE(1) & 0x03);
    bool right   = active((CAN_BYTE(1) >> 4) & 0x03);
    m_e_turn_left->SetValue(left);
    m_e_turn_right->SetValue(right);
    m_e_poslight->SetValue(pos);
    m_e_beam_dipped->SetValue(dipped);
    m_e_beam_main->SetValue(mainbm);
    StandardMetrics.ms_v_env_headlights->SetValue(dipped || mainbm);
    break;
  }

  case 0x00FEF105: // MC voltage and speed + Power
  {
    // SPEED:
    u = ((((unsigned int)CAN_BYTE(2) & 0xff) << 8) +
         ((unsigned int)CAN_BYTE(1) & 0xff));
    if (u != 0xffff) {
      vx1_speed = u;
      *StdMetrics.ms_v_pos_speed = (float)vx1_speed * 0.00390625;
    }
    // StandardMetrics.ms_v_pos_speed->SetValue((float)(((((int)CAN_BYTE(2)&0xff)<<8)
    // + ((int)CAN_BYTE(1)&0xff))*0.00390625));
    // Don't update battery voltage too quickly (as it jumps around like crazy)
    if (StandardMetrics.ms_v_bat_voltage->Age() > 10) {
      StandardMetrics.ms_v_bat_voltage->SetValue((int)CAN_BYTE(6));

      // StandardMetrics.ms_v_bat_temp->SetValue((float)((((int)CAN_BYTE(7)&0x07)<<8)+CAN_BYTE(6))/10);
    }
    // Phase current (bytes 5,4, 0.478 A/bit, unsigned)
    m_mc_phase_a->SetValue((float)CAN_UINTL(4) * 0.478f, Amps);

    // CURRENT & POWER:
    // The current byte is unsigned (0.488 A/bit). Owner's hypothesis for the
    // sign: it depends on the twist grip position, i.e. regen braking
    // (grip reversed while moving, throttle = 0) = current into the battery.
    // OVMS convention: v.b.current / v.b.power are positive when the battery
    // is delivering power (output), negative when charging/regenerating.
    // To be checked on the bike (the sign of the "Amp Seconds" in 0x00EEE005
    // could be used as a cross-check).
    float bus_a = (float)(CAN_BYTE(7) * 0.488);
    if (m_regen_active)
      bus_a = -bus_a;
    StandardMetrics.ms_v_bat_current->SetValue(bus_a);
    StandardMetrics.ms_v_bat_power->SetValue(bus_a * (float)CAN_BYTE(6) / 1000.0f); // kW
    break;
  }

  case 0x00FEF505: // Motor controller limits / torque factors (PGN FEF5, 1 s)
  {
    // Byte 0: max bus current (1 A/bit, reduced as the cell voltage reaches
    // its minimum). Bytes 1..4: torque factors for hot battery / motor / cap
    // / heatsink, bytes 5: overall torque factor = the lowest of them; all
    // 0..64 = 0..100 %. Bytes 7,6: max phase current, 0.478 A/bit.
    const float pct = 100.0f / 64.0f;
    float tf = (float)CAN_BYTE(5) * pct;
    m_mc_bus_max_a->SetValue((float)CAN_BYTE(0), Amps);
    m_mc_tf_batt->SetValue((float)CAN_BYTE(1) * pct, Percentage);
    m_mc_tf_motor->SetValue((float)CAN_BYTE(2) * pct, Percentage);
    m_mc_tf_cap->SetValue((float)CAN_BYTE(3) * pct, Percentage);
    m_mc_tf_heatsink->SetValue((float)CAN_BYTE(4) * pct, Percentage);
    m_mc_tf->SetValue(tf, Percentage);
    m_mc_phase_max_a->SetValue((float)CAN_UINTL(6) * 0.478f, Amps);
    // torque is scaled by this factor: below 100 % the torque is limited
    m_mc_derating->SetValue(tf < 99.0f);
    break;
  }

  case 0x00FDF040: // BMS Summary
  {
    // int k = (((CAN_BYTE(7)&0xf0)>>4)&0xf);
    int v1 =
        (((int)(CAN_BYTE(0) & 0xFF) << 4) & 0xFF0) + ((int)CAN_BYTE(5) & 0xF);
    int v2 = (((int)(CAN_BYTE(1) & 0xFF) << 4) & 0xFF0) +
             (((int)CAN_BYTE(5) >> 4) & 0xF);
    int v3 =
        (((int)(CAN_BYTE(2) & 0xFF) << 4) & 0xFF0) + ((int)CAN_BYTE(6) & 0xF);
    int v4 = (((int)(CAN_BYTE(3) & 0xFF) << 4) & 0xFF0) +
             (((int)CAN_BYTE(6) >> 4) & 0xF);
    int v5 =
        (((int)(CAN_BYTE(4) & 0xFF) << 4) & 0xFF0) + ((int)CAN_BYTE(7) & 0xF);
    if ((v1 != 0xfff) && (v2 != 0xfff) && (v3 != 0xfff) && (v4 != 0xfff) &&
        (v5 != 0xfff) && (v1 != 0) && (v2 != 0) && (v3 != 0) && (v4 != 0) &&
        (v5 != 0)) {
      // Voltages
      int k = (((CAN_BYTE(7) & 0xf0) >> 4) & 0xf);
      k = ((k * 5) - 5);
      BmsSetCellVoltage(k, 0.0015 * v1);
      BmsSetCellVoltage(k + 1, 0.0015 * v2);
      BmsSetCellVoltage(k + 2, 0.0015 * v3);
      BmsSetCellVoltage(k + 3, 0.0015 * v4);
      BmsSetCellVoltage(k + 4, 0.0015 * v5);
      // ESP_LOGD(TAG, "BMS4%02x %03x %03x %03x %03x %03x", k, v1, v2, v3, v4,
      // v5);
    }
    break;
  }

  case 0x00F00300: // Gear selector
  {
    // Switch states, byte 3 (spec PGN F003, ICM): bit 0 front brake lever
    // (right), bit 2 rear brake lever (left), bit 4 kill switch, bit 5 seat,
    // bit 6 side stand. Raw bits, polarity as named in the spec / the header
    // comments (1 = brake applied, kill switch on, seat open, stand down):
    // to be checked on the bike.
    if (p_frame->FIR.B.DLC >= 4) {
      m_e_brake_front->SetValue((CAN_BYTE(3) & 0x01) != 0);
      m_e_brake_rear->SetValue((CAN_BYTE(3) & 0x04) != 0);
      m_e_killswitch->SetValue((CAN_BYTE(3) & 0x10) != 0);
      m_e_seat->SetValue((CAN_BYTE(3) & 0x20) != 0);
      m_e_sidestand->SetValue((CAN_BYTE(3) & 0x40) != 0);
    }

    // accelerator throttle:
    u = ((((unsigned int)CAN_BYTE(1) & 0xff) << 8) +
         ((unsigned int)CAN_BYTE(0) & 0xff));

    // Twist grip (bounds kept as validated by the owner): 625 = neutral
    // (dead band 0x026C..0x0276 = 620..630), 625..835 = drive (throttle
    // 0..100% over 210 counts), 625..535 = regen (0..100% over 90 counts).
    // Signed arithmetic: the former unsigned (625 - u) * -100 wrapped around.
    //
    // Owner's description of the grip:
    //  - at standstill, reversing the grip engages reverse gear;
    //  - while riding forward, reversing the grip is regenerative braking.
    // So the "reversed grip" range means reverse gear only if the "R"
    // indicator is lit, or - as long as the "R" indicator has never been seen
    // lit (SA of that signal is ambiguous in the spec: 0x00 or 0x05) - when
    // the bike is (almost) at standstill. Regen never sets gear = -1.
    bool speed_low = vx1_speed < 256; // < 1 km/h (speed unit: 1/256 km/h)
    int pct;
    bool regen = false;
    if (u > 0x0276) {
      pct = ((int)u - 625) * 100 / 210;
      if (pct > 100) pct = 100;
      *StdMetrics.ms_v_env_gear = (int)(m_r_active ? -1 : 1);
      *StdMetrics.ms_v_env_throttle = (float)pct;
      *StdMetrics.ms_v_env_footbrake = (float)0;
    } else if (u < 0x026C) {
      pct = (625 - (int)u) * 100 / 90;
      if (pct > 100) pct = 100;
      bool reverse = m_r_active || (!m_r_works && speed_low);
      if (reverse) {
        // reverse gear: the reversed grip is the (reverse) throttle
        *StdMetrics.ms_v_env_gear = (int)-1;
        *StdMetrics.ms_v_env_throttle = (float)pct;
        *StdMetrics.ms_v_env_footbrake = (float)0;
      } else {
        // regenerative braking while moving forward: gear stays "forward"
        regen = true;
        *StdMetrics.ms_v_env_gear = (int)1;
        *StdMetrics.ms_v_env_footbrake = (float)pct;
        *StdMetrics.ms_v_env_throttle = (float)0;
      }
    } else {
      // Neutral Throttle position between 620 and 630
      pct = 0;
      *StdMetrics.ms_v_env_gear = (int)(m_r_active ? -1 : 0);
      *StdMetrics.ms_v_env_throttle = (float)0;
      *StdMetrics.ms_v_env_footbrake = (float)0;
    }
    m_regen_active = regen;
    StdMetrics.ms_v_env_regenbrake->SetValue(regen);

    // vx1_accel_pedal / vx1_kickdown_level are UINT8: store the percentage
    // (the raw 10 bit value was truncated before)
    vx1_accel_pedal = (UINT8)pct;
    vx1_kickdown_level = (UINT8)pct;

    break;
  }

  case 0x00FEE04C:
  {
    // Estimated range:
    StandardMetrics.ms_v_bat_range_est->SetValue((float)(CAN_UINT32L(4)) * 0.5, Kilometers);
    // ESP_LOGV(TAG, "IncomingFrameCan1: Range estimated %d",
    // StandardMetrics.ms_v_bat_range_est);
    break;
  }

  case 0x00fee24c: // Charger: running consumption
  {
    // Byte 0: running Km/Ah average over an 8 sample window (0.8 km), 0.1 km/Ah
    m_b_kmah_window->SetValue((float)CAN_BYTE(0) * 0.1f);
    break;
  }

  case 0x00fef84c: // Charger: charge cycle counters
  {
    // Bytes 1,0: opportunity charge count; bytes 3,2: deep charge count
    // (lifetime, 1 count/bit).
    m_c_cycles_opp->SetValue((int)CAN_UINTL(0));
    m_c_cycles_deep->SetValue((int)CAN_UINTL(2));
    break;
  }

  case 0x00fef94c: // Charger: discharge / consumption / lifetime
  {
    // Byte 0: km this discharge (1 km/bit); byte 1: Ah used this discharge
    // (1 Ah/bit); byte 2: average km/Ah of this discharge (0.1 km/Ah/bit);
    // byte 3: lifetime average km/Ah (0.1); bytes 5,4: lifetime Ah discharged
    // (1 Ah/bit); bytes 7,6: lifetime km (1 km/bit).
    m_b_disch_km->SetValue((float)CAN_BYTE(0), Kilometers);
    m_b_disch_ah->SetValue((float)CAN_BYTE(1), AmpHours);
    m_b_kmah_avg->SetValue((float)CAN_BYTE(2) * 0.1f);
    m_b_kmah_life->SetValue((float)CAN_BYTE(3) * 0.1f);
    StdMetrics.ms_v_bat_coulomb_used_total->SetValue((float)CAN_UINTL(4), AmpHours);
    m_b_km_life->SetValue((float)CAN_UINTL(6), Kilometers);
    break;
  }

  case 0x00fef14c: // Charging Status Nimh ?
  {
    // Spec (PGN FEF1, SA 0x4C): bytes 2,1 = charge current "pointer",
    // 1 A per 2560 counts (the charger reuses the speed field, 1 A = 10 km/h).
    // The former code read bytes 1,0 / 256 ("charge_v").
    // The former test depended on a member that was never set, so this frame
    // forced v.c.charging=false / v.c.state=done on every reception,
    // overriding the charger status decoded from 0x00FEF74C. The
    // charge-in-progress flag is now owned by 0x00FEF74C; this frame only
    // derives the state.
    float charge_a = (float)((CAN_BYTE(2) << 8) | CAN_BYTE(1)) / 2560;
    bool charging = (charge_a > 0.05f) && StandardMetrics.ms_v_charge_inprogress->AsBool();
    StandardMetrics.ms_v_charge_pilot->SetValue(charging);
    StandardMetrics.ms_v_charge_mode->SetValue("standard");
    // "done" only after a charge (not at power-up with the bike idle), so
    // that the framework's charge done notification means a finished charge.
    if (charging)
      StandardMetrics.ms_v_charge_state->SetValue("charging");
    else if (StandardMetrics.ms_v_charge_state->AsString() == "charging")
      StandardMetrics.ms_v_charge_state->SetValue("done");
    StandardMetrics.ms_v_charge_substate->SetValue("onrequest");
    break;
  }

  case 0x00fef74c: // Charger status
  {
    // m_v_preheat_timer1_enabled->SetValue( CAN_BYTE(0) & 0x1 );
    // m_v_preheat_timer2_enabled->SetValue( CAN_BYTE(3) & 0x1 );
    if (((int)CAN_BYTE(0) & 0x0A) != 0) {
      StdMetrics.ms_v_charge_inprogress->SetValue(true);
      StdMetrics.ms_v_charge_current->SetValue(
          (float)(CAN_BYTE(4) * 0.1)); // Charger Output Current
      StdMetrics.ms_v_charge_voltage->SetValue(
          (unsigned int)CAN_BYTE(7)); // Charger Output Volts
    } else {
      StdMetrics.ms_v_charge_inprogress->SetValue(false);
      StdMetrics.ms_v_charge_current->SetValue(0);
      StdMetrics.ms_v_charge_voltage->SetValue(0);
    }
    break;
  }

  case 0x00fefc4c: // SOC
  {
    // Byte 0 = "Battery Indicator Level" (fuel gauge), 0.4 %/bit; the owner
    // confirmed the 0.390625 %/bit scale (100/256).
    StandardMetrics.ms_v_bat_soc->SetValue((float)(CAN_BYTE(0) * 0.390625));
    // Byte 1 = charger heatsink temperature, 1 degC/bit
    StandardMetrics.ms_v_charge_temp->SetValue((float)CAN_BYTE(1), Celcius);
    break;
  }

  case 0x00fefd4c: // Charger power
  {
    // Bytes 3,2 = "Charger Output Power", 1 W/bit. This is the charger OUTPUT
    // power (toward the battery); the input (grid) power is not available.
    StandardMetrics.ms_v_charge_power->SetValue((float)CAN_UINTL(2), Watts);
    break;
  }

  case 0x00ff0a4c: // Charger Status
  {
    // The charger does not know the remaining charge time: bytes 5,4 used to
    // feed v.c.time, but for the lithium charger they are the "Charge Current
    // (Lithium)", 0.1 A/bit (for NiMh they are the rest/end mode minutes).
    // Published as xvv.c.current.li, v.c.time is no longer set.
    m_c_current_li->SetValue((float)CAN_UINTL(4) * 0.1f, Amps);
    // Byte 1: bit 0 = charge active, bits 3:1 = charge mode
    m_c_active->SetValue((CAN_BYTE(1) & 0x01) != 0);
    switch ((CAN_BYTE(1) >> 1) & 0x07) {
      case 0: m_c_mode->SetValue("CP"); break;
      case 1: m_c_mode->SetValue("CC"); break;
      case 2: m_c_mode->SetValue("EC"); break;
      case 3: m_c_mode->SetValue("CP>CC rest"); break;
      default: m_c_mode->SetValue("unknown"); break;
    }
    // Byte 3: battery voltage, filtered over 1 s, 1 V/bit
    m_c_volt_filt->SetValue((float)CAN_BYTE(3), Volts);
    break;
  }

  case 0x00fee14c: // Charger: lifetime / running charge counters, end reasons
  {
    // Byte 4: Ah delivered during this charge, 0.25 Ah/bit.
    float ah = (float)CAN_BYTE(4) * 0.25f;
    m_c_ah->SetValue(ah, AmpHours);
    // Energy of the running charge: the Ah increments x the charger voltage
    // at that moment, integrated (the charger resets its counter at each
    // new charge). The first value after power-up is only a reference.
    if (m_ah_last >= 0) {
      if (ah < m_ah_last) {
        m_charge_wh = 0;
      } else if (ah > m_ah_last) {
        float v = StdMetrics.ms_v_charge_voltage->AsFloat();
        if (v <= 0) v = m_c_volt_filt->AsFloat();
        m_charge_wh += (ah - m_ah_last) * v;
      }
      StdMetrics.ms_v_charge_kwh->SetValue(m_charge_wh / 1000.0f, kWh);
    }
    m_ah_last = ah;
    // Bytes 3,2: lifetime Ah delivered by the charger (1 Ah/bit, rolls over
    // at 65535). Charger side only: regen Ah are not included.
    StdMetrics.ms_v_bat_coulomb_recd_total->SetValue((float)CAN_UINTL(2), AmpHours);
    // Bytes 6,7: end of charge reasons
    UpdateChargeEndReason(CAN_BYTE(6), CAN_BYTE(7));
    break;
  }

  case 0x18fee617:
  {
    // PGN FEE6 / SA 0x17 = Instrument Cluster clock (spec "PGN - All"):
    //   byte 0..2 = HH:MM:SS, byte 3..5 = YY:MM:DD, byte 6 = ambient light.
    // Not used. (Ready/Go are NOT here: byte 0 is the clock hour. They are
    // sent by the motor controller in 0x00FF0505 byte 0, see above.)
    break;
  }

  case 0x00FEF340: // BMS brick module temperatures
  {
    int k = ((CAN_BYTE(7) & 0xf0) >> 4);
    // Cell temperature: signed 8 bit (assumed, to be verified at sub-zero
    // temperatures; the owner believes it is signed but has not tested it).
    int v1 = (int)(int8_t)CAN_BYTE(1);
    BmsSetCellTemperature(k, v1);
    // ESP_LOGD(TAG, "BMS %01x %02x", k, v1);
    break;
  }

  case 0x18EF05F9:
  {
      // --------------------------------------------------------------------------
      // *** VIN ***
      // last 7 digits of real VIN, in nibbles, reverse:
      // (assumption: no hex digits)
      //if (!vx1_vin[0]) // we only need to process this once
      //{
      //  vx1_vin[0] = '0' + CAN_NIB(7);
      //  vx1_vin[1] = '0' + CAN_NIB(6);
      //  vx1_vin[2] = '0' + CAN_NIB(5);
      //  vx1_vin[3] = '0' + CAN_NIB(4);
      //  vx1_vin[4] = '0' + CAN_NIB(3);
      //  vx1_vin[5] = '0' + CAN_NIB(2);
      //  vx1_vin[6] = '0' + CAN_NIB(1);
      //  vx1_vin[7] = 0;
      //  *StdMetrics.ms_v_vin = (string) vx1_vin;
      //}
      break;
   }




  default:
  {
    break;
  }

 }
}

void OvmsVehicleVectrixVX1::IncomingFrameCan2(CAN_frame_t *p_frame) {

  uint8_t *can_databuffer = p_frame->data.u8;

  // JK BMS JK-DZ08-BxA24S (x = 1, 2, 3 A equalizer), CAN addresses 0x001..0x00F.
  // Two BMS are fitted: 0x001 (cells 1..20) and 0x002 (cells 21..37).
  //
  // Response to request 0xFF (len 1 byte) sent to the BMS address,
  // answered on the same address:
  // Frame 1 : 0x01, Byte#1#2 (Temp °C), Byte#3#4 (*10mv TotalVoltage), Byte#5#6 (AverageVoltageCell), Byte#7 identify quantity
  // Frame 2 : 0x02, Highest cell, Lowest Cell, Balance with report, Byte#3#4, largest volt diff mV, Byte#6#7 equalizer current mA
  // Frame 3 : 0x03, Byte#1#2 Trigger Diff voltage mV, Byte#3#4 max balance current mA, Balanced switch, Nb of cells, Byte#7 nothing
  // Frame 4 : 0x04, cell Number, byte#2#3 cell voltage N mV, byte#4#5 cell voltage N+1 mV, byte#6#7 cell voltage N+2 mV
  // Notes :Equalization and alarm bytes "Balance with report"
  //  BIT0 means equalized battery (0) Stanby / (1) charging cell
  //  BIT1 means equalized battery (0) Stanby / (1) discharge cell
  //  BIT4 Number of units set (0) match correctly / (1) don't match
  //  BIT5 Wire Resistance is (0) normal / (1) Bad
  // Identify quantity is number of cell check by BMS, number of cells is the numer put in setting
  // The Cell Number N is the number of the firt cell voltage in the frame (0 based)
  // Balanced Switch : 0x01 = On / 0x00 = Off

  // Only accept frames from the two known BMS (any other CAN2 traffic was
  // previously decoded as BMS #1 data) and only complete 8 byte frames
  // (all frame types read up to byte 7).
  int bmsn = p_frame->MsgID;
  if (p_frame->FIR.B.FF != CAN_frame_std || (bmsn != 1 && bmsn != 2))
    return;
  if (p_frame->FIR.B.DLC < 8)
    return;

  switch (CAN_BYTE(0))
  {
    case 0x01: // Temperation °C, Total Voltage, Average Cell Voltage, Number Cell Check
    {
      int tempjk = (int16_t)CAN_UINT(1); // Temperature Sensor (signed)
      // Temperature readings are 0 based (arrangement: 2 sensors):
      // BMS #1 -> index 0, BMS #2 -> index 1 (index 2 was out of range
      // and silently dropped by BmsSetCellTemperature)
      if (m_cfg_jkbms)
        BmsSetCellTemperature(bmsn - 1, tempjk);
      int totalvoltagejk = CAN_UINT(3); // Total Voltage BMS
      int avgvoltagecell = CAN_UINT(5); // Average Voltage Cell
      int detectedcell = CAN_BYTE(7); // Number of Cell detected
      ESP_LOGD(TAG, "BMS Nb : %02d, Temp : %02d, TotalVoltage : %04d, AvgCellVolt : %04d, NbCell : %02d", bmsn, tempjk, totalvoltagejk, avgvoltagecell, detectedcell);
      break;
    }
    case 0x02: // Highest Cell Number, Lowest Cell Number, Status Equal, Max diff Volt mV, Equal Current mA
    {
      int highestcell = CAN_BYTE(1); // Number highest Cell
      int lowestcell = CAN_BYTE(2); // Number Lowest Cell
      int balstatus = CAN_BYTE(3); // Balance status report
      int voltdiff = CAN_UINT(4); // Largest volt Differential
      int equalizcurrent = CAN_UINT(6); // Equalization current realtime
      ESP_LOGD(TAG, "BMS %d NbH : %02d, NbL : %02d, BalStatus : %02x, VolDiff : %04d, EquaCurr : %04d", bmsn, highestcell, lowestcell, balstatus, voltdiff, equalizcurrent);
      break;
    }
    case 0x03: // Setting BMS Trigger Diff Voltage mV, Max Balance Current Ma, Active Balanced, Nb cell Setting
    {
      int triggerdiffvolt = CAN_UINT(1); // Trigger diff voltage for balancing
      int maxbalcurr = CAN_UINT(3); // Max Current Set for balancing
      int balswitch = CAN_BYTE(5); // Balancing switch 0x00 = Off; 0x01 = On
      int nbcellset = CAN_BYTE(6); // Number Cells Set
      ESP_LOGD(TAG, "BMS %d triggerV : %04d, MaxCurr : %04d, SwitchBal : %02x, NbCellSet : %02d", bmsn, triggerdiffvolt, maxbalcurr, balswitch, nbcellset);
      break;
    }
    case 0x04: // Cell voltage N, N+1 and N+2 in mV
    {
      // BMS #1 handles cells 0..19, BMS #2 cells 20..36 of the pack.
      // Same mapping as the former per-frame switch (N = 0,3,6..18),
      // but only the 3 cells carried by this frame are updated: the former
      // code pushed all 37 cells (incl. stale / never received ones) into
      // the BMS statistics on every frame.
      const int first = (bmsn == 2) ? 20 : 0;
      const int limit = (bmsn == 2) ? BATT_CELLS : 20;
      int n = CAN_BYTE(1);
      for (int j = 0; j < 3; j++) {
        int idx = first + n + j;
        if (n + j >= 24 || idx >= limit)
          break;
        jkbms_cell[idx].volt_act = CAN_UINT(2 + 2 * j);
        if (m_cfg_jkbms)
          BmsSetCellVoltage(idx, (float) jkbms_cell[idx].volt_act * 0.001);
      }
      break;
    }
    default:
      break;
  }
}

OvmsVehicle::vehicle_command_t OvmsVehicleVectrixVX1::CommandStartBalance()
  {
  CAN_frame_t frame;
  memset(&frame,0,sizeof(frame));

  frame.origin = m_can2;
  frame.FIR.U = 0;
  frame.FIR.B.DLC = 2;
  frame.FIR.B.FF = CAN_frame_std;
  frame.MsgID = 0x001;
  frame.data.u8[0] = 0xF6;
  frame.data.u8[1] = 0x01; // Active Balance
  m_can2->Write(&frame);

  return Success;
  }

OvmsVehicle::vehicle_command_t OvmsVehicleVectrixVX1::CommandStopBalance()
  {
  CAN_frame_t frame;
  memset(&frame,0,sizeof(frame));

  frame.origin = m_can2;
  frame.FIR.U = 0;
  frame.FIR.B.DLC = 2;
  frame.FIR.B.FF = CAN_frame_std;
  frame.MsgID = 0x001;
  frame.data.u8[0] = 0xF6;
  frame.data.u8[1] = 0x00; // Stop Balance
  m_can2->Write(&frame);

  return Success;
  }

void OvmsVehicleVectrixVX1::SendRequestInfoBmsOne()
  {
  CAN_frame_t frame;
  memset(&frame,0,sizeof(frame));

  frame.origin = m_can2;
  frame.FIR.U = 0;
  frame.FIR.B.DLC = 1;
  frame.FIR.B.FF = CAN_frame_std;
  frame.MsgID = 0x001;
  frame.data.u8[0] = 0xFF; //Request Info
  m_can2->Write(&frame);

  }
void OvmsVehicleVectrixVX1::SendRequestInfoBmsTwo()
  {
  CAN_frame_t frame;
  memset(&frame,0,sizeof(frame));

  frame.origin = m_can2;
  frame.FIR.U = 0;
  frame.FIR.B.DLC = 1;
  frame.FIR.B.FF = CAN_frame_std;
  frame.MsgID = 0x002;
  frame.data.u8[0] = 0xFF; //Request Info
  m_can2->Write(&frame);

  }

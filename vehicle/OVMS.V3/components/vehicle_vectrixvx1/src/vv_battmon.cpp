/**
 * Project:      Open Vehicle Monitor System
 * Module:       Renault Twizy battery monitor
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

//#include <math.h>

#include "vv_battmon.h"
#include "metrics_standard.h"
#include "ovms_notify.h"
#include "string_writer.h"

#include "vehicle_vectrixvx1.h"

/**
 * BatteryInit:
 */
void OvmsVehicleVectrixVX1::BatteryInit()
{
  ESP_LOGI(TAG, "battmon subsystem init");

  // BMS configuration:
  //    Note: layout currently fixed to 10 voltages + 1 temperature per module,
  //          this may need refinement for custom batteries
  //BmsSetCellArrangementVoltage(40, 10);
  //BmsSetCellArrangementTemperature(4, 1);
  //BmsSetCellLimitsVoltage(2.6, 3.60);
  //BmsSetCellLimitsTemperature(-5, 35);
  //BmsSetCellDefaultThresholdsVoltage(0.020, 0.030);
  //BmsSetCellDefaultThresholdsTemperature(2.0, 3.0);

  // Default: original pack BMS on CAN1 (0x00FDF040 / 0x00FEF340).
  // Set config xvv jkbms to true to use the JK BMS on CAN2 instead.
  if (m_cfg_jkbms)
    {
    BmsSetCellArrangementVoltage(37, 1);
    BmsSetCellArrangementTemperature(2, 1);
    BmsSetCellLimitsVoltage(3.2, 4.2);
    }
  else
    {
    BmsSetCellArrangementVoltage(40, 10);
    BmsSetCellArrangementTemperature(4, 1);
    // Sanity range only: the BMS itself flags UV < 2.65 V / OV > 3.65 V, the
    // charger fault codes use LoCell < 2.7 V / HiCell >= 3.7 V. The previous
    // 3.60 V upper bound discarded valid readings near full charge.
    BmsSetCellLimitsVoltage(2.0, 4.2);
    }
  // Charger faults: battery hot > 45 C (charge) / 50 C (discharge), so readings
  // up to 70 C must be accepted (the previous 35 C bound dropped normal values).
  BmsSetCellLimitsTemperature(-20, 70);
  BmsSetCellDefaultThresholdsVoltage(0.020, 0.030);
  BmsSetCellDefaultThresholdsTemperature(2.0, 3.0);

}

/**
 * BatteryReset: reset deviations, alerts & watches
 */
void OvmsVehicleVectrixVX1::BatteryReset()
{
  ESP_LOGD(TAG, "battmon reset");

  BmsResetCellStats();

}
/**
 * Ticker1: Called every second
 */
void OvmsVehicleVectrixVX1::ConfigChanged(OvmsConfigParam* param)
{
  if (param && param->GetName() != "xvv")
    return;
  m_cfg_cap_nom_ah = MyConfig.GetParamValueFloat("xvv", "cap_nom_ah", 0);
  bool prev = m_cfg_jkbms;
  m_cfg_jkbms = MyConfig.GetParamValueBool("xvv", "jkbms", false);
  if (prev != m_cfg_jkbms)
    {
    ESP_LOGI(TAG, "BMS source set to %s", m_cfg_jkbms ? "JK" : "OEM");
    BatteryReset();
    BatteryInit();
    }
}

void OvmsVehicleVectrixVX1::Ticker10(uint32_t ticker)
{
  // Poll the JK equalizers only when they are selected as the pack BMS source.
  if (!m_cfg_jkbms)
    return;
  ESP_LOGD(TAG, "Send Request BMS");
  SendRequestInfoBmsOne();
  SendRequestInfoBmsTwo();
}

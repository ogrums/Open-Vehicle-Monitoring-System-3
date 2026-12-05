=============
Vectrix VX-1
=============

Vehicle Type: **VV**

At present, support for the Vectrix VX-1 in OVMS is experimental and under development. This vehicle type should not be used by anyone other than those actively involved in development of support for this vehicle.

----------------
Support Overview
----------------

=========================== ==============
Function                    Support Status
=========================== ==============
Hardware                    No specific requirements
Vehicle Cable               DB9 to DB9 Data Cable for OVMS
GSM Antenna                 Open Vehicles OVMS GSM Antenna (or any compatible antenna)
GPS Antenna                 Universal GPS Antenna (SMA Connector) (or any compatible antenna)
SOC Display                 Not currently supported
Range Display               Not currently supported
GPS Location                Yes (provide by OVMS)
Speed Display               Yes
Temperature Display         Not currently supported
BMS v+t Display             Yes (Only with Li battery)
TPMS Display                No
Charge Status Display       Not currently supported
Charge Interruption Alerts  No
Charge Control              No
Cabin Pre-heat/cool Control No
Lock/Unlock Vehicle         No
Valet Mode Control          No
Others                      tba
=========================== ==============

------------
Vehicle cable
------------

The Vectrix have one CAN-bus available on the DB9 port. You can use a simple straight through Cable DB9 F/F.

In case you want to build your own cable, here’s the pinout:

======= ======= ========
DB9-F   DB9-F   Signal
1       1       Not Connected
2       2       CAN-0L (can Low)
3       3       Chassis / Power GND
4       4       Not Connected
5       5       Shield
6       6       Not Connected
7       7       CAN-0H (can High)
8       8       Not Connected
9       9       +5V Vehicle Power
======= ======= ========

--------
Contents
--------

.. toctree::
   :maxdepth: 1

   metrics_std

----------------------------
Metrics decoded from the CAN
----------------------------

All read-only (the module never sends on the bike bus). Frames use 29 bit
J1939 style IDs; "FEF1/05" = PGN FEF1, source address 0x05. Status:
*untested* = decoded from the CAN documentation, not yet checked on the bike.

========================================= ======================================= ============
Metric                                    Source                                  Unit
========================================= ======================================= ============
v.c.temp                                  FEFC/4C byte 1                          degC
v.c.power (charger output)                FEFD/4C bytes 3,2                       W -> kW
v.c.kwh (running charge)                  FEE1/4C byte 4 integrated with V        kWh
xvv.c.active / xvv.c.mode                 FF0A/4C byte 1                          bool / text
xvv.c.voltage.filt                        FF0A/4C byte 3                          V
xvv.c.current.li                          FF0A/4C bytes 5,4 x 0.1                 A
xvv.c.ah                                  FEE1/4C byte 4 x 0.25                   Ah
xvv.c.end.reason / xvv.c.end.raw          FEE1/4C bytes 6,7                       text
v.b.power                                 FEF1/05 byte 6 x byte 7 x 0.488         kW
v.b.cac                                   EEE0/05 bytes 5,4                       Ah
v.b.soh (needs config xvv cap_nom_ah)     v.b.cac / nominal                       %
v.b.coulomb.used.total                    FEF9/4C bytes 5,4                       Ah
v.b.coulomb.recd.total                    FEE1/4C bytes 3,2                       Ah
xvv.c.cycles.opp / xvv.c.cycles.deep      FEF8/4C bytes 1,0 / 3,2                 count
xvv.b.km.life                             FEF9/4C bytes 7,6                       km
xvv.b.discharge.km / xvv.b.discharge.ah   FEF9/4C bytes 0 / 1                     km / Ah
xvv.b.kmah.avg / .life / .window          FEF9/4C bytes 2 / 3, FEE2/4C byte 0     0.1 km/Ah
xvv.e.brake.front / .rear                 F003/00 byte 3 bits 0 / 2               bool
xvv.e.killswitch / .seat / .sidestand     F003/00 byte 3 bits 4 / 5 / 6           bool
xvv.e.turn.left / .right / .poslight      FF0F/00 (assumed ID) bytes 0,1          bool
xvv.e.beam.dipped / .main, v.e.headlights FF0F/00 (assumed ID) bytes 0,1          bool
v.e.regenbrake                            derived from the twist grip             bool
xvv.mc.cap1 / cap2 / cap3                 FF05/05 bytes 4 / 5 / 6                 degC
xvv.mc.phase.current                      FEF1/05 bytes 5,4 x 0.478               A
xvv.mc.phase.max / xvv.mc.bus.max         FEF5/05 bytes 7,6 x 0.478 / byte 0      A
xvv.mc.torque.factor (.batt .motor .cap   FEF5/05 byte 5 (1..4) x 100/64          %
.heatsink), xvv.mc.derating
========================================= ======================================= ============

``v.b.current`` / ``v.b.power`` are negative while regenerating (grip reversed
while moving). ``v.e.gear`` is -1 only in reverse gear ("R" indicator, or the
grip reversed at standstill when the indicator was never seen).
At the end of a charge the standard ``charge.done`` notification includes the
Ah, the kWh and the end reason.

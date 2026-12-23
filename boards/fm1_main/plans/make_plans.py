#!/usr/bin/env python3
"""Writes the per-sheet schematic plans (JSON, 1.27 mm units) that kicad_edit draws.
Run: python3 make_plans.py   -> power.json, mcu.json, audio.json, midi.json, controls.json, display.json
"""
import json, os
HERE = os.path.dirname(os.path.abspath(__file__))
CO, REV, DATE = "FM1 pocket FM synthesizer", "A", "2026-12-22"

R = "Resistor_SMD:R_0402_1005Metric"; C4 = "Capacitor_SMD:C_0402_1005Metric"
C6 = "Capacitor_SMD:C_0603_1608Metric"; C8 = "Capacitor_SMD:C_0805_2012Metric"
UR, SM = "UNI-ROYAL", "Samsung Electro-Mechanics"
DB = {  # key: (symbol, value, footprint, mpn, lcsc, maker)
 "33R": ("Device:R_Small_US", "33R", R, "0402WGF330JTCE", "C25105", UR),
 "47R": ("Device:R_Small_US", "47R", R, "0402WGF470JTCE", "C25118", UR),
 "220R": ("Device:R_Small_US", "220R", R, "0402WGF2200TCE", "C25091", UR),
 "470R": ("Device:R_Small_US", "470R", R, "0402WGF4700TCE", "C25117", UR),
 "910R": ("Device:R_Small_US", "910R", R, "0402WGF9100TCE", "C44933", UR),
 "1k": ("Device:R_Small_US", "1k", R, "0402WGF1001TCE", "C11702", UR),
 "1.2k": ("Device:R_Small_US", "1.2k", R, "0402WGF1201TCE", "C25862", UR),
 "5.1k": ("Device:R_Small_US", "5.1k", R, "0402WGF5101TCE", "C25905", UR),
 "10k": ("Device:R_Small_US", "10k", R, "0402WGF1002TCE", "C25744", UR),
 "68k": ("Device:R_Small_US", "68k", R, "0402WGF6802TCE", "C36871", UR),
 "100k": ("Device:R_Small_US", "100k", R, "0402WGF1003TCE", "C25741", UR),
 "620k": ("Device:R_Small_US", "620k", R, "RC0402FR-07620KL", "C137952", "YAGEO"),
 "1M": ("Device:R_Small_US", "1M", R, "0402WGF1004TCE", "C26083", UR),
 "2.2nF": ("Device:C_Small", "2.2nF", C4, "0402B222K500NT", "C1531", "Fenghua"),
 "10nF": ("Device:C_Small", "10nF", C4, "CL05B103KB5NNNC", "C15195", SM),
 "100nF": ("Device:C_Small", "100nF", C4, "CL05B104KO5NNNC", "C1525", SM),
 "1uF": ("Device:C_Small", "1uF", C4, "CL05A105KA5NQNC", "C52923", SM),
 "2.2uF": ("Device:C_Small", "2.2uF", C4, "CL05A225MQ5NSNC", "C12530", SM),
 "10uF": ("Device:C_Small", "10uF", C6, "CL10A106KP8NNNC", "C19702", SM),
 "10uF25": ("Device:C_Small", "10uF 25V", C8, "CL21A106KAYNNNE", "C15850", SM),
 "RN10k": ("Device:R_Pack04", "4x10k", "Resistor_SMD:R_Array_Convex_4x0603", "4D03WGJ0103T5E", "C29718", UR),
 "RN33": ("Device:R_Pack04", "4x33R", "Resistor_SMD:R_Array_Convex_4x0402", "4D02WGJ0330TCE", "C25501", UR),
 "DSW": ("Device:D_Small", "1N4148W", "Diode_SMD:D_SOD-123", "1N4148W", "C81598", "Semtech"),
 "RED": ("Device:LED_Small", "RED", "LED_SMD:LED_0603_1608Metric", "KT-0603R", "C2286", "Hubei KENTO"),
 "GRN": ("Device:LED_Small", "GREEN", "LED_SMD:LED_0603_1608Metric", "19-217/G7C-AN1P2/6T", "C2986030", "Everlight"),
 "SMF5": ("Device:D_Zener_Small", "SMF5.0A", "Diode_SMD:D_SOD-123F", "SMF5.0A", "C19077497", "hongjiacheng"),
 "ESD5": ("Device:D_TVS_Small", "H5VND5B", "Diode_SMD:D_SOD-523", "H5VND5B", "C20615818", "hongjiacheng"),
 "FB600": ("Device:FerriteBead_Small", "600R@100MHz", "Inductor_SMD:L_0603_1608Metric", "GZ1608D601TF", "C1002", "Sunlord"),
 "PTC2A": ("Device:Polyfuse_Small", "2A hold", "Fuse:Fuse_1206_3216Metric", "BSMD1206-200-12V", "C883135", "BHFUSE"),
 "NTC": ("Device:Thermistor_NTC", "10k B3435", R.replace("0402_1005", "0603_1608"), "SDNT1608X103F3435FTF", "C525660", "Sunlord"),
 "PMOS": ("Transistor_FET:AO3401A", "AO3401A", "Package_TO_SOT_SMD:SOT-23", "AO3401A", "C15127", "AOS"),
 "NMOS": ("Transistor_FET:AO3400A", "AO3400A", "Package_TO_SOT_SMD:SOT-23", "AO3400A", "C20917", "AOS"),
 "TACT": ("Switch:SW_Push", None, "fm1:SW_Push_XKB_TS-1187A", "TS-1187A-B-A-B", "C318884", "XKB Connection"),
 "BOOT": ("Switch:SW_Push", "BOOT", "Button_Switch_SMD:SW_SPST_EVQP7C", "EVQP7C01P", "C388883", "Panasonic"),
 "SLIDE": ("Switch:SW_SPDT", "MSK12C02", "fm1:SW_SPDT_MSK12C02", "MSK12C02", "C431540", "SHOU HAN"),
 "JACK": ("Connector_Audio:AudioJack3_SwitchT", None, "fm1:Jack_3.5mm_PJ-327C-4A", "PJ-327C-4A", "C145813", "Korean Hroparts"),
 "ENC": ("Device:RotaryEncoder_Switch_MP", None, "fm1:Encoder_Bourns_PEC11R-4215F-S", "PEC11R-4215F-S0024", "C143790", "Bourns"),
 "POT": ("Device:R_Potentiometer_MountingPin", "10k lin", "fm1:Potentiometer_Alps_RK09K_Vertical", "RK09K1130A5R", "C209779", "ALPSALPINE"),
 "USBC": ("Connector:USB_C_Receptacle_USB2.0_16P", "USB-C", "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12", "TYPE-C-31-M-12", "C165948", "Korean Hroparts"),
 "USBLC6": ("Power_Protection:USBLC6-2SC6", "USBLC6-2SC6", "Package_TO_SOT_SMD:SOT-23-6", "USBLC6-2SC6", "C7519", "STMicroelectronics"),
 "BQ24074": ("Battery_Management:BQ24074RGT", "BQ24074RGT", "Package_DFN_QFN:VQFN-16-1EP_3x3mm_P0.5mm_EP1.68x1.68mm", "BQ24074RGTR", "C54313", "Texas Instruments"),
 "TLV757": ("Regulator_Linear:TLV75733PDBV", "TLV75733P", "Package_TO_SOT_SMD:SOT-23-5", "TLV75733PDBVR", "C485517", "Texas Instruments"),
 "LP5907": ("Regulator_Linear:LP5907MFX-3.3", "LP5907-3.3", "Package_TO_SOT_SMD:SOT-23-5", "LP5907MFX-3.3/NOPB", "C80670", "Texas Instruments"),
 "PH2": ("Connector_Generic:Conn_01x02", "LiPo JST-PH", "Connector_JST:JST_PH_S2B-PH-K_1x02_P2.00mm_Horizontal", "S2B-PH-K-S(LF)(SN)", "C173752", "JST"),
 "SPK": ("Connector_Generic:Conn_01x02", "SPEAKER 8R", "Connector_Molex:Molex_PicoBlade_53261-0271_1x02-1MP_P1.25mm_Horizontal", "ZX-MX1.25-2PWT", "C7430468", "Megastar"),
 "S3": ("RF_Module:ESP32-S3-WROOM-1", "ESP32-S3-WROOM-1", "RF_Module:ESP32-S3-WROOM-1", "ESP32-S3-WROOM-1-N16R8", "C2913202", "Espressif"),
 "HDR6": ("Connector_Generic:Conn_01x06", "DEBUG", "Connector_PinHeader_2.54mm:PinHeader_1x06_P2.54mm_Vertical", "DNP", "", ""),
 "DAC": ("Audio:CS4344", "CJC4344H", "Package_SO:MSOP-10_3x3mm_P0.5mm", "CJC4344H", "C41417669", "ESHINE"),
 "PAM": ("Amplifier_Audio:PAM8908", "PAM8908", "Package_DFN_QFN:QFN-16-1EP_3x3mm_P0.5mm_EP1.7x1.7mm", "PAM8908JER", "C33233", "Diodes Incorporated"),
 "MAX": ("fm1:MAX98357A", "MAX98357AETE", "Package_DFN_QFN:TQFN-16-1EP_3x3mm_P0.5mm_EP1.23x1.23mm", "MAX98357AETE+T", "C910544", "Analog Devices"),
 "H11": ("Isolator:H11L1", "H11L1S", "Package_DIP:SMDIP-6_W9.53mm", "H11L1S(TA)", "C78589", "Everlight"),
 "595": ("74xx:74HC595", "74HC595PW", "Package_SO:TSSOP-16_4.4x5mm_P0.65mm", "74HC595PW,118", "C5948", "Nexperia"),
 "165": ("74xx:74HC165", "74HC165PW", "Package_SO:TSSOP-16_4.4x5mm_P0.65mm", "74HC165PW,118", "C80696", "Nexperia"),
 "TFT": ("fm1:ER-TFT013-1_FPC24", "ER-TFT013-1", "fm1:FPC_24P_P0.50_AFC42-S24FMA-1H", "AFC42-S24FMA-1H", "C2908589", "JUSHUO"),
}

class B:
    def __init__(s, title, color):
        s.d = {"title": title, "color": color, "parts": [], "wires": [], "power": [], "labels": [], "nc": [], "flags": []}
    def p(s, ref, key, x, y, rot=0, value=None, mirror=None, text=None):
        lib, val, fp, mpn, lcsc, mk = DB[key]
        q = {"ref": ref, "lib": lib, "value": value or val, "at": [x, y], "fp": fp, "mpn": mpn}
        if rot: q["rot"] = rot
        if mirror: q["mirror"] = mirror
        if text: q["text"] = text
        if lcsc: q["fields"] = {"LCSC": lcsc, "Manufacturer": mk}
        s.d["parts"].append(q); return s
    def w(s, *pts):
        s.d["wires"].append([p if isinstance(p, str) else list(p) for p in pts]); return s
    def pw(s, where, net, **k):
        e = {"net": net, **k}
        e["pin" if isinstance(where, str) else "at"] = where if isinstance(where, str) else list(where)
        s.d["power"].append(e); return s
    def gnd(s, *w):
        for x in w: s.pw(x, "GND")
        return s
    def l(s, where, net, dir=None, **k):
        e = {"net": net, **k}
        if isinstance(where, str): e["pin"] = where
        else: e["at"] = list(where); e["dir"] = dir or "right"
        s.d["labels"].append(e); return s
    def nc(s, *p): s.d["nc"] += p; return s
    def fl(s, *p): s.d["flags"] += [list(x) for x in p]; return s

def iface(groups, singles, room=0):
    """Sheet interface: right-hand labels stay; the left-hand twin of each marks where the
    hierarchical label (single) or the bus entry (bus member) goes after the sheet is drawn."""
    b = B("Sheet interface", "grey"); y = 0
    if room:  # holds the space for the bus lead and its hierarchical label; deleted after the sheet is drawn
        b.w((8 - room, 0), (2, 0)); b.l((8 - room, 0), "ROOM", "left"); b.l((2, 0), "ROOM", "right")
    for g, members in groups:
        y += 4
        for m in members:
            n = f"{g}.{m}"; b.w((4, y), (10, y)); b.l((4, y), n, "left"); b.l((10, y), n, "right"); y += 2
        y += 2
    for n in singles:
        b.w((4, y), (10, y)); b.l((4, y), n, "left"); b.l((10, y), n, "right"); y += 4
    return b

def out(name, title, comment, blocks, notes, netclasses, rows=None, paper="auto"):
    pl = {"paper": paper, "title": title, "rev": REV, "date": DATE, "company": CO, "comments": [comment],
          "blocks": [b.d for b in blocks], "netclasses": netclasses, "notes": notes}
    if rows: pl["rows"] = rows
    json.dump(pl, open(os.path.join(HERE, name + ".json"), "w"), indent=1)

NC_PWR = [{"name": "Power", "color": "red", "nets": ["VBUS", "VSYS", "VBAT", "VSW", "+3V3", "+3V3A"]}]

# ------------------------------------------------------------------ POWER
a = B("USB-C receptacle and data ESD", "purple")
a.p("J101", "USBC", 0, 0).p("U101", "USBLC6", 32, 0)
a.w("J101.A4", (18, -12)).pw((18, -12), "VBUS").l("J101.A5", "CC1").l("J101.B5", "CC2")
a.w("J101.A7", (14, -2), (14, 0)).w("J101.B7", "U101.1").w("J101.A6", "U101.3").w("J101.B6", (14, 4), (14, 2))
a.w("J101.A1", (10, 18)).fl((10, 18)).nc("J101.A8", "J101.B8").gnd("J101.SH", "J101.A1", "U101.2").pw("U101.5", "VBUS")
a.l("U101.6", "USB.D_N").l("U101.4", "USB.D_P")

b = B("CC termination and source sensing", "purple")
for i, (y, n) in enumerate(((0, "CC1"), (12, "CC2"))):
    b.p(f"R{101+i}", "5.1k", 0, y + 4).p(f"R{103+i}", "100k", 10, y, 90)
    b.l((-4, y), n, "left").w((-4, y), (0, y), f"R{103+i}.1").w((0, y), f"R{101+i}.1").gnd(f"R{101+i}.2")
b.w("R103.2", (18, 0), (18, 12), "R104.2").p("C101", "10nF", 24, 10).w((18, 6), (24, 6), (30, 6)).w((24, 6), "C101.1")
b.gnd("C101.2").l((30, 6), "CC_SNS")

c = B("LiPo charger with power path (USB 500 mA default, 1.3 A fast mode)", "orange")
c.p("U102", "BQ24074", 0, 0)
c.w("U102.13", (0, -18), (-38, -18)).p("D101", "SMF5", -38, -14, 270).p("C102", "10uF25", -28, -14).p("C103", "100nF", -16, -14)
c.w((-38, -18), "D101.1").w((-28, -18), "C102.1").w((-16, -18), "C103.1").pw((-28, -18), "VBUS").gnd("D101.2", "C102.2", "C103.2")
c.nc("U102.15")
c.w("U102.4", (-40, -4), (-40, 14)).gnd((-40, 14))
c.w("U102.14", (-32, -2), "R107.1").p("R107", "68k", -32, 12)
c.w("U102.12", (-24, 6), "R106.1").p("R106", "1.2k", -24, 12)
c.w("U102.16", (-16, 8), "R105.1").p("R105", "910R", -16, 12)
c.gnd("R105.2", "R106.2", "R107.2", "U102.8").l("U102.6", "CHG_EN1").l("U102.5", "CHG_FAST")
c.w("U102.10", (22, -8), (32, -8)).p("C104", "10uF", 22, -4).p("C105", "10uF", 32, -4).w((22, -8), "C104.1").w((32, -8), "C105.1")
c.pw((22, -8), "VSYS").gnd("C104.2", "C105.2")
c.w("U102.2", (16, -2)).pw((16, -2), "VBAT")
c.w("U102.1", (14, 2), (14, 4), (26, 4), "TH101.1").p("TH101", "NTC", 26, 11).gnd("TH101.2")
c.l("U102.7", "PGOOD_N").l("U102.9", "CHG_N")
c.fl((-38, -18))

d = B("Charge indicators", "green")
d.l((0, 0), "CHG_N", "left").w((0, 0), "D102.1").p("D102", "RED", 8, 0).w("D102.2", "R108.1").p("R108", "1k", 18, 0, 90)
d.l((0, 8), "PGOOD_N", "left").w((0, 8), "D103.1").p("D103", "GRN", 8, 8).w("D103.2", "R109.1").p("R109", "1k", 18, 8, 90)
d.w("R108.2", (24, 0), (24, 8), "R109.2").pw((24, 0), "VSYS")
d.l((0, 16), "CHG_N", "left").w((0, 16), "D104.1").p("D104", "DSW", 8, 16).w("D104.2", (14, 16)).l((14, 16), "CHG_STAT")

e = B("Fast-charge select (EN1 = NOT EN2)", "orange")
e.p("Q101", "NMOS", 0, 0).p("R110", "100k", 2, -10).p("R111", "100k", -10, 4)
e.w("R110.2", "Q101.3").w((2, -6), (8, -6)).l((8, -6), "CHG_EN1").pw("R110.1", "VSYS")
e.l((-16, 0), "CHG_FAST", "left").w((-16, 0), (-10, 0), "Q101.1").w((-10, 0), "R111.1").gnd("R111.2", "Q101.2")

f = B("Battery input, fuse and reverse-polarity cut-off", "red")
f.p("J102", "PH2", 0, 0, mirror="y", text="above").p("F101", "PTC2A", 12, 0, 90)
f.w("J102.1", "F101.1").pw("J102.2", "GND")
f.p("Q102", "PMOS", 28, 2, 90, text="above").w("F101.2", "Q102.3").w((18, 0), (18, 6)).l((18, 6), "BAT_IN", "bottom")
f.p("R112", "100k", 28, 14).w("Q102.1", "R112.1").gnd("R112.2")
f.p("Q103", "PMOS", 54, 6, mirror="x", text="right").w("Q103.3", (56, 12), "R112.1")
f.p("R113", "100k", 44, 6, 90).w("R113.2", "Q103.1").w((38, 6), "R113.1").l((38, 6), "BAT_IN", "left")
f.w("Q102.2", (56, 0), (68, 0)).w((56, 0), "Q103.2").p("C106", "10uF", 68, 4).w((68, 0), "C106.1").gnd("C106.2").pw((68, 0), "VBAT")

g = B("Battery voltage sense", "teal")
g.p("R114", "1M", 0, 0).p("R115", "1M", 0, 8).w("R114.2", "R115.1").p("C107", "100nF", 10, 8).w((0, 4), (10, 4), (16, 4)).w((10, 4), "C107.1")
g.l((16, 4), "VBAT_SNS").pw("R114.1", "VBAT").gnd("R115.2", "C107.2")

h = B("Power switch (slide switch drives the load switch gate)", "red")
h.p("Q104", "PMOS", 0, 4, mirror="x", text="right").w((-24, 0), (-12, 0), (2, 0), "Q104.2").pw((-24, 0), "VSYS")
h.p("C108", "100nF", -24, 2, text="left").p("R116", "100k", -12, 2, text="left").w((-24, 0), "C108.1").w((-12, 0), "R116.1")
h.w("C108.2", (-12, 4)).w("R116.2", (-12, 4)).w((-12, 4), "Q104.1").p("R117", "10k", -12, 8, text="left").w((-12, 4), "R117.1")
h.w("R117.2", (-12, 16), "SW101.2").p("SW101", "SLIDE", -4, 16).nc("SW101.1").pw("SW101.3", "GND")
h.w("Q104.3", (16, 8), (26, 8)).p("C109", "10uF", 16, 12).p("C110", "10uF", 26, 12).w((16, 8), "C109.1").w((26, 8), "C110.1")
h.pw((16, 8), "VSW").gnd("C109.2", "C110.2").fl((26, 8))

i1 = B("+3V3 digital rail, 1 A", "blue")
i1.p("U103", "TLV757", 0, 0).p("C111", "10uF", -18, 2).w("C111.1", (-18, -2), "U103.1").w((-10, -2), (-10, 0), "U103.3").pw((-18, -2), "VSW")
i1.w("U103.5", (14, -2), (24, -2), (34, -2)).p("C112", "10uF", 14, 2).p("C113", "100nF", 24, 2).w((14, -2), "C112.1").w((24, -2), "C113.1")
i1.pw((14, -2), "+3V3").gnd("C111.2", "C112.2", "C113.2", "U103.2")
i1.p("R118", "1k", 34, 2).w((34, -2), "R118.1").p("D105", "GRN", 34, 10, 90).w("R118.2", "D105.2").gnd("D105.1")

j = B("+3V3A low-noise audio rail, 250 mA", "teal")
j.p("U104", "LP5907", 0, 0).p("C114", "1uF", -18, 2).w("C114.1", (-18, -2), "U104.1").w((-10, -2), (-10, 0), "U104.3").pw((-18, -2), "VSW")
j.w("U104.5", (14, -2), (24, -2)).p("C115", "1uF", 14, 2).p("C116", "10uF", 24, 2).w((14, -2), "C115.1").w((24, -2), "C116.1")
j.pw((14, -2), "+3V3A").gnd("C114.2", "C115.2", "C116.2", "U104.2")

ifp = iface([("USB", ["D_P", "D_N"])], ["CC_SNS", "VBAT_SNS", "CHG_STAT", "CHG_FAST"], room=18)
b.fl()
out("power", "Power: USB-C, charger, battery, rails", "VBUS 5 V in, 1S LiPo, VSYS 4.4 V max, VSW switched, +3V3 and +3V3A",
    [a, b, ifp, c, d, e, f, g, h, i1, j],
    ["1. BQ24074 runs the synth from USB while it charges the cell (dynamic power path).",
     "2. ISET 910 ohm = 0.98 A, ILIM 1.2 k = 1.3 A, TMR 68 k = 9 h safety timer, NTC window 0 to 50 C.",
     "3. CHG_FAST low or floating keeps the USB 500 mA limit; firmware sets it only after CC_SNS reads a 1.5 A or 3 A source.",
     "4. Q102 and Q103 block a reversed cell even with USB plugged in; F101 opens on a short.",
     "5. SW101 only carries gate current: Q104 switches the load with a soft start of about 1 ms.",
     "6. The charger stays alive with the power switch off."],
    NC_PWR + [{"name": "USB", "color": "purple", "nets": ["USB.*"]}], paper="A3")

# ------------------------------------------------------------------ MCU
u = B("ESP32-S3 module (16 MB flash, 8 MB PSRAM)", "blue")
u.p("U201", "S3", 0, 0)
L = {"3": "EN", "27": "BOOT", "39": "VBAT_SNS", "38": "CC_SNS", "15": "TFT.RST", "4": "KB.SCK", "5": "KB.MOSI", "6": "KB.MISO", "7": "KB.LATCH",
     "12": "MIDI_RX", "17": "ENC.B4", "18": "VOL", "19": "ENC.A4", "20": "ENC.B3", "21": "ENC.A3", "22": "ENC.B2", "8": "I2S_MCLK", "9": "I2S_BCLK",
     "37": "UART_TX", "36": "UART_RX", "10": "I2S_LRCK", "11": "I2S_DOUT", "13": "USB.D_N", "14": "USB.D_P", "23": "ENC.A2",
     "31": "TFT.BL", "26": "SPK_EN", "16": "HP_EN", "24": "ENC.B1", "25": "ENC.A1"}
for k, n in L.items(): u.l(f"U201.{k}", n)
u.nc("U201.28", "U201.29", "U201.30").pw("U201.2", "+3V3").gnd("U201.1")
u.p("RN201", "RN33", 24, 6, 90, text="above")
for mp, rp, op, n in ((35, 8, 1, "MOSI"), (34, 7, 2, "DC"), (33, 6, 3, "SCLK"), (32, 5, 4, "CS")):
    u.w(f"U201.{mp}", f"RN201.{rp}").l(f"RN201.{op}", f"TFT.{n}")

v = B("I2S source termination", "teal")
v.p("RN202", "RN33", 0, 0, 90, text="above")
for rp, op, n in ((8, 1, "MCLK"), (7, 2, "BCLK"), (6, 3, "LRCK"), (5, 4, "DOUT")):
    v.l(f"RN202.{rp}", f"I2S_{n}").l(f"RN202.{op}", f"I2S.{n}")

w = B("Module supply decoupling", "red")
for k, (r, val) in enumerate((("C201", "10uF"), ("C202", "10uF"), ("C203", "100nF"), ("C204", "100nF"))): w.p(r, val, 10 * k, 0)
w.w("C201.1", "C202.1").w("C202.1", "C203.1").w("C203.1", "C204.1").w("C201.2", "C202.2").w("C202.2", "C203.2").w("C203.2", "C204.2")
w.pw("C201.1", "+3V3").gnd("C201.2")

x = B("Reset and boot", "orange")
x.p("R201", "10k", 0, 0).p("C205", "1uF", 0, 8).w("R201.2", "C205.1").w((0, 4), (8, 4)).l((8, 4), "EN").pw("R201.1", "+3V3").gnd("C205.2")
x.p("R202", "10k", 26, 0).pw("R202.1", "+3V3").w("R202.2", (26, 4), (30, 4), "SW201.1").p("SW201", "BOOT", 38, 4).w("SW201.2", (44, 4), (44, 8)).gnd((44, 8))
x.w((26, 4), (26, 10)).l((26, 10), "BOOT", "bottom")

y_ = B("Amplifier enables stay low at reset", "green")
y_.p("R203", "100k", 0, 4).w((0, 0), "R203.1").w((-4, 0), (0, 0)).l((-4, 0), "SPK_EN", "left").gnd("R203.2")
y_.p("R204", "100k", 18, 4).w((18, 0), "R204.1").w((14, 0), (18, 0)).l((14, 0), "HP_EN", "left").gnd("R204.2")

z = B("Debug header (UART, reset, boot), not fitted", "grey")
z.p("J201", "HDR6", 0, 0, text="right")
z.w("J201.1", (-16, -4)).pw((-16, -4), "+3V3").l("J201.2", "EN").l("J201.3", "UART_TX").l("J201.4", "UART_RX").l("J201.5", "BOOT").pw("J201.6", "GND")

ifm = iface([("USB", ["D_P", "D_N"]), ("I2S", ["MCLK", "BCLK", "LRCK", "DOUT"]), ("KB", ["SCK", "MOSI", "MISO", "LATCH"]),
             ("TFT", ["SCLK", "MOSI", "CS", "DC", "RST", "BL"]), ("ENC", ["A1", "B1", "A2", "B2", "A3", "B3", "A4", "B4"])],
            ["VBAT_SNS", "CC_SNS", "VOL", "MIDI_RX", "HP_EN", "SPK_EN"], room=32)
BUSNC = [{"name": "USB", "color": "purple", "nets": ["USB.*"]}, {"name": "I2S", "color": "teal", "nets": ["I2S.*", "I2S_*"]},
         {"name": "Panel SPI", "color": "green", "nets": ["TFT.*", "KB.*"]}]
out("mcu", "MCU: ESP32-S3 with USB and Bluetooth LE", "Dual-core 240 MHz with FPU: FM engine on core 1, UI, USB and BLE on core 0",
    [u, ifm, w, x, v, y_, z],
    ["1. GPIO35 to 37 are used by the octal PSRAM inside the N16R8 module.",
     "2. GPIO45 and GPIO46 are strapping pins and must be low at reset: they drive the two amplifier enables, which want the same.",
     "3. Native USB on GPIO19/20 carries USB audio, USB MIDI and the USB-JTAG debug port.",
     "4. Hold BOOT while plugging in USB to enter the ROM loader; the button is behind a hole in the rear wall.",
     "5. Encoders use the four pulse counters; volume, battery and CC sensing use ADC1, which works while the radio is on."],
    NC_PWR + BUSNC, paper="A3")

# ------------------------------------------------------------------ AUDIO
a = B("Stereo I2S DAC", "teal")
a.p("U301", "DAC", 0, 0)
for p, n in ((1, "DOUT"), (2, "BCLK"), (3, "LRCK"), (4, "MCLK")): a.l(f"U301.{p}", f"I2S.{n}")
a.w("U301.9", (0, -22), (-24, -22)).p("C305", "10uF", -24, -18).p("C306", "100nF", -12, -18).w((-24, -22), "C305.1").w((-12, -22), "C306.1")
a.pw((-24, -22), "+3V3A").gnd("C305.2", "C306.2", "U301.8")
a.w("U301.5", (-16, 6), (-26, 6)).p("C301", "10uF", -26, 10).p("C302", "100nF", -16, 10).w((-26, 6), "C301.1").w((-16, 6), "C302.1").gnd("C301.2", "C302.2")
a.w("U301.6", (16, 6), (26, 6)).p("C303", "10uF", 26, 10).p("C304", "100nF", 16, 10).w((26, 6), "C303.1").w((16, 6), "C304.1").gnd("C303.2", "C304.2")
a.w("U301.10", (12, -4), (12, -22), "R302.1").p("R302", "470R", 20, -22, 90).w("R302.2", (30, -22), (36, -22)).l((36, -22), "DAC_R")
a.p("C308", "2.2nF", 30, -18).w((30, -22), "C308.1").gnd("C308.2")
a.w("U301.7", (14, 0), (14, -8), "R301.1").p("R301", "470R", 20, -8, 90).w("R301.2", (30, -8), (36, -8)).l((36, -8), "DAC_L")
a.p("C307", "2.2nF", 30, -4).w((30, -8), "C307.1").gnd("C307.2")

b = B("Headphone amplifier input coupling", "teal")
for k, (r, src, dst) in enumerate((("C309", "DAC_L", "INL_P"), ("C310", None, "INL_N"), ("C311", "DAC_R", "INR_P"), ("C312", None, "INR_N"))):
    y = 8 * k
    b.p(r, "1uF", 0, y, 90).w(f"{r}.2", (6, y)).l((6, y), dst)
    if src: b.w((-6, y), f"{r}.1").l((-6, y), src, "left")
    else: b.w((-8, y), f"{r}.1").gnd((-8, y))

c = B("Ground-referenced headphone amplifier, 0 dB", "green")
c.p("U302", "PAM", 0, 0)
c.w("U302.14", (0, -28), (-26, -28)).p("C316", "10uF", -26, -24).p("C317", "100nF", -14, -24).w((-26, -28), "C316.1").w((-14, -28), "C317.1")
c.pw((-26, -28), "+3V3A").gnd("C316.2", "C317.2")
c.l("U302.13", "HP_EN").w("U302.6", (-32, -10)).pw((-32, -10), "+3V3A").w("U302.7", (-26, -8)).gnd((-26, -8))
for p, n in ((2, "INL_P"), (1, "INL_N"), (3, "INR_P"), (4, "INR_N")): c.l(f"U302.{p}", n)
c.p("C313", "2.2uF", 20, -10).w("U302.11", "C313.1").w("U302.9", (20, -6), "C313.2")
c.l("U302.16", "HP_L").l("U302.5", "HP_R")
c.w("U302.12", (26, 10), "C314.1").p("C314", "2.2uF", 26, 14).w("U302.8", (16, 12), "C315.1").p("C315", "2.2uF", 16, 16).gnd("C314.2", "C315.2")
c.w("U302.17", (-2, 18), (2, 18), "U302.15").w("U302.10", (0, 18)).gnd((0, 18))

d = B("Headphone / line output jack", "green")
d.p("J301", "JACK", 52, 0, 180, value="PHONES", text="above")
d.l((0, -16), "HP_L", "left").w((0, -16), "FB301.1").p("FB301", "FB600", 8, -16, 90).w("FB301.2", (20, -16), (30, -16), (40, -16), (40, -4), "J301.T")
d.p("R303", "10k", 20, -12).p("D302", "ESD5", 30, -12, 90).w((20, -16), "R303.1").w((30, -16), "D302.2").gnd("R303.2", "D302.1")
d.l((0, 0), "HP_R", "left").w((0, 0), "FB302.1").p("FB302", "FB600", 8, 0, 90).w("FB302.2", (20, 0), (30, 0), "J301.R")
d.p("R304", "10k", 20, 4).p("D303", "ESD5", 30, 4, 90).w((20, 0), "R304.1").w((30, 0), "D303.2").gnd("R304.2", "D303.1")
d.pw("J301.S", "GND").w("J301.TN", (44, -6), (44, -12)).l((44, -12), "HP_SW", "top")

e = B("Plug detect and speaker auto-mute", "orange")
e.l((-4, 0), "HP_SW", "left").w((-4, 0), (4, 0), "R306.1").p("R305", "1M", 4, -4).w("R305.2", (4, 0)).pw("R305.1", "+3V3").p("R306", "100k", 12, 0, 90)
e.w("R306.2", (22, 0), (32, 0), "Q301.1").p("C318", "100nF", 22, 4).w((22, 0), "C318.1").gnd("C318.2").w((32, 0), (32, 8)).l((32, 8), "HP_DET", "bottom")
e.p("Q301", "NMOS", 42, 0).gnd("Q301.2").w("Q301.3", (44, -8), "R307.1").p("R307", "620k", 54, -8, 90).w("R307.2", (60, -8)).l((60, -8), "SPK_EN")
e.w((44, -8), (44, -12)).l((44, -12), "SPK_SD", "top")

f = B("Class-D speaker amplifier, 6 dB, (L+R)/2 mono", "red")
f.p("U303", "MAX", 0, 0)
for p, n in ((1, "DOUT"), (16, "BCLK"), (14, "LRCK")): f.l(f"U303.{p}", f"I2S.{n}")
f.l("U303.4", "SPK_SD").w("U303.2", (-28, 4)).pw((-28, 4), "VSW")
f.w("U303.7", (0, -22), (-24, -22)).p("C319", "10uF", -24, -18).p("C320", "100nF", -12, -18).w((-24, -22), "C319.1").w((-12, -22), "C320.1")
f.pw((-24, -22), "VSW").gnd("C319.2", "C320.2").w("U303.3", (-2, 12), (2, 12), "U303.17").gnd((0, 12))
f.p("J302", "SPK", 28, -6, text="right").w("U303.9", "J302.1").w("U303.10", "J302.2")

ifa = iface([("I2S", ["MCLK", "BCLK", "LRCK", "DOUT"])], ["HP_EN", "SPK_EN", "HP_DET"])
out("audio", "Audio: DAC, headphone amplifier, speaker amplifier", "48 kHz stereo; speaker mutes in hardware when headphones are plugged in",
    [a, b, c, d, e, f, ifa],
    ["1. MCLK is 256 x fs; the DAC works out the ratio by itself.",
     "2. R301/C307 and R302/C308 roll off the DAC images at 154 kHz.",
     "3. The headphone amplifier makes its own negative rail, so the jack needs no output capacitors and doubles as a line output.",
     "4. The jack tip switch opens on insertion: HP_DET goes high and Q301 pulls SPK_SD low, which shuts the speaker amplifier down without firmware.",
     "5. R307 with the 100 k inside U303 puts 0.46 V on SD_MODE, which selects the left plus right mix.",
     "6. U301 is pin compatible with CS4344 and GC4344."],
    NC_PWR + [BUSNC[1]], paper="A3")

# ------------------------------------------------------------------ MIDI
a = B("MIDI IN, 3.5 mm TRS Type A, opto-isolated current loop", "purple")
a.p("J401", "JACK", 0, 0, mirror="x", value="MIDI IN", text="above")   # pins right: TN -6, T -4, R 0, S 2
a.nc("J401.TN")
a.w("J401.R", (10, 0), (10, 2), "R401.1").p("R401", "220R", 18, 2, 90).w("R401.2", (30, 2), (40, 2), (40, 8), (42, 8), "U401.1")
a.p("U401", "H11", 52, 10)
a.w("J401.T", (26, -4), (26, 16), (30, 16), (40, 16), (40, 12), "U401.2").p("D401", "DSW", 30, 9, 270)
a.w((30, 2), "D401.1").w("D401.2", (30, 16))
a.w("J401.S", (6, 2), (6, 8), "C402.1").p("C402", "100nF", 6, 14).gnd("C402.2")
a.w("U401.6", (52, -8), (76, -8)).p("R402", "1k", 66, 0).p("C401", "100nF", 76, -4).w((66, -8), "R402.1").w((76, -8), "C401.1").pw((66, -8), "+3V3")
a.w("U401.4", (66, 10), (72, 10)).w("R402.2", (66, 10)).l((72, 10), "MIDI_RX").gnd("U401.5", "C401.2")
ifi = iface([], ["MIDI_RX"])
out("midi", "MIDI input", "31.25 kbaud current loop, isolated from the synth ground",
    [a, ifi],
    ["1. Type A wiring: ring is the current source (DIN pin 4), tip is the sink (DIN pin 5).",
     "2. The loop is isolated: the sleeve only reaches ground through C402, so there is no ground loop hum.",
     "3. H11L1 has a Schmitt output; it switches at 1.6 mA, well under the 5 mA of a 5 V source and the 3 mA of a 3.3 V one.",
     "4. D401 protects the LED from reversed plugs and Type B cables."],
    NC_PWR, paper="A4")

# ------------------------------------------------------------------ CONTROLS
NOTES = ["C3", "C#3", "D3", "D#3", "E3", "F3", "F#3", "G3", "G#3", "A3", "A#3", "B3", "C4", "C#4", "D4", "D#4", "E4", "F4", "F#4", "G4", "G#4", "A4", "A#4", "B4", "C5", "C#5", "D5"]
FUNC = ["OCT-", "OCT+", "SHIFT", "MENU", "MODE", "FX", "ARP", "SEQ", "REC", "PLAY"]
keys = [(f"SW{501+i}", f"D{501+i}", n) for i, n in enumerate(NOTES)] + [(f"SW{531+i}", f"D{531+i}", n) for i, n in enumerate(FUNC)]
m = B("Key matrix, 7 columns x 6 rows, one diode per key (full N-key rollover)", "blue")
CW, RH = 24, 14
for i, (sw, dd, n) in enumerate(keys):
    col, row = divmod(i, 6); cx, ry = col * CW, row * RH
    m.p(dd, "DSW", cx, ry + 4, 90, text="left").p(sw, "TACT", cx + 6, ry + 6, value=n, text="below")
    m.w((cx, ry), f"{dd}.2").w(f"{dd}.1", f"{sw}.1").w(f"{sw}.2", (cx + 14, ry + 6))
for r in range(6): m.w((-4, r * RH), (( (6 if r == 0 else 5) * CW), r * RH)).l((-4, r * RH), f"ROW{r}", "left")
for k in range(7): m.w((k * CW + 14, -4), (k * CW + 14, (5 if k < 6 else 0) * RH + 6)).l((k * CW + 14, -4), f"COL{k}", "top")

q = B("Column driver", "green")
q.p("U501", "595", 0, 0).l("U501.14", "KB.MOSI").l("U501.11", "KB.SCK").l("U501.12", "KB.LATCH").w("U501.10", (-24, -2)).pw((-24, -2), "+3V3").pw("U501.13", "GND")
for k, p in enumerate((15, 1, 2, 3, 4, 5, 6)): q.l(f"U501.{p}", f"COL{k}")
q.l("U501.7", "CHG_FAST").nc("U501.9").gnd("U501.8")
q.w("U501.16", (0, -18), (16, -18)).pw((0, -18), "+3V3").p("C501", "100nF", 16, -14).w((16, -18), "C501.1").gnd("C501.2")

r_ = B("Row reader", "green")
r_.p("U502", "165", 0, 0).w("U502.10", (-26, -12)).gnd((-26, -12))
for k, p in enumerate((11, 12, 13, 14, 3, 4)): r_.l(f"U502.{p}", f"ROW{k}")
r_.l("U502.5", "HP_DET").l("U502.6", "CHG_STAT").l("U502.1", "KB.LATCH").l("U502.2", "KB.SCK").pw("U502.15", "GND")
r_.l("U502.9", "KB.MISO").nc("U502.7").gnd("U502.8")
r_.w("U502.16", (0, -28), (16, -28)).pw((0, -28), "+3V3").p("C502", "100nF", 16, -24).w((16, -28), "C502.1").gnd("C502.2")

s = B("Pull-ups", "orange")
def pack(ref, x, nets):
    s.p(ref, "RN10k", x, 0, text="right")
    s.w(f"{ref}.8", (x - 4, -6), (x + 2, -6), f"{ref}.5").w(f"{ref}.7", (x - 2, -6)).w(f"{ref}.6", (x, -6)).pw((x, -6), "+3V3")
    for p, n in zip((1, 2, 3, 4), nets):
        if n: s.l(f"{ref}.{p}", n)
        else: s.nc(f"{ref}.{p}")
pack("RN501", 0, ["ROW0", "ROW1", "ROW2", "ROW3"]); pack("RN502", 22, ["ROW4", "ROW5", "CHG_STAT", None])
pack("RN503", 44, ["ENC.A1", "ENC.B1", "ENC.A2", "ENC.B2"]); pack("RN504", 66, ["ENC.A3", "ENC.B3", "ENC.A4", "ENC.B4"])

encs = []
for k in range(4):
    t = B(f"Encoder {k+1}", "purple"); e_ = f"ENC50{k+1}"
    t.p(e_, "ENC", 0, 0, value="PEC11R", text="above")
    t.w(f"{e_}.A", (-8, -2), (-8, -8), (-20, -8), (-26, -8)).l((-26, -8), f"ENC.A{k+1}", "left")
    t.w(f"{e_}.B", (-8, 2), (-8, 10), (-20, 10), (-26, 10)).l((-26, 10), f"ENC.B{k+1}", "left")
    t.w(f"{e_}.C", (-12, 0)).gnd((-12, 0), f"{e_}.MP")
    t.p(f"C{511+2*k}", "10nF", -20, -4).p(f"C{512+2*k}", "10nF", -20, 14).w((-20, -8), f"C{511+2*k}.1").w((-20, 10), f"C{512+2*k}.1").gnd(f"C{511+2*k}.2", f"C{512+2*k}.2")
    t.l(f"{e_}.S1", "COL6").w(f"{e_}.S2", (8, 2), (8, 6), f"D{541+k}.1").p(f"D{541+k}", "DSW", 14, 6).w(f"D{541+k}.2", (18, 6)).l((18, 6), f"ROW{k+1}")
    encs.append(t)

vv = B("Volume", "teal")
vv.p("RV501", "POT", 0, 0, mirror="x", text="right").pw("RV501.3", "+3V3").gnd("RV501.1").pw("RV501.MP", "GND").w("RV501.2", (10, 0), (16, 0)).p("C503", "100nF", 10, 4).w((10, 0), "C503.1").gnd("C503.2").l((16, 0), "VOL")
ifc = iface([("KB", ["SCK", "MOSI", "MISO", "LATCH"]), ("ENC", ["A1", "B1", "A2", "B2", "A3", "B3", "A4", "B4"])], ["VOL", "HP_DET", "CHG_STAT", "CHG_FAST"])
out("controls", "Controls: 27-key keyboard, 10 buttons, 4 encoders, volume", "One SPI byte per column scans 41 switches every 0.5 ms",
    [m, q, r_, s, ifc] + encs + [vv],
    ["1. The SPI chip select is active high and idles low: its rising edge latches the next column in U501 and freezes the rows in U502.",
     "2. A pressed key pulls its row to about 0.6 V through one diode, below the 0.99 V input low limit of U502 at 3.3 V.",
     "3. One diode per switch gives full N-key rollover with no ghost notes.",
     "4. Encoder pushes sit in column 6, rows 1 to 4.",
     "5. U502 also reads headphone detect and charge status; the spare output of U501 selects fast charging."],
    NC_PWR + [BUSNC[2]], paper="A2")

# ------------------------------------------------------------------ DISPLAY
a = B("1.3 inch 240 x 240 IPS TFT (ST7789), 4-wire SPI", "blue")
a.p("J601", "TFT", 0, 0, text="split")
for p, n in ((18, "RST"), (17, "CS"), (16, "SCLK"), (15, "DC"), (13, "MOSI")): a.l(f"J601.{p}", f"TFT.{n}")
a.w("J601.14", (-14, 4), (-26, 4)).w("J601.19", (-14, 6), (-14, 4)).pw((-26, 4), "+3V3").nc("J601.4", "J601.3")
a.w("J601.21", (-2, -24), (-14, -24), (-26, -24)).w("J601.20", (2, -14), (-2, -14)).p("C601", "1uF", -26, -20).p("C602", "100nF", -14, -20)
a.w((-26, -24), "C601.1").w((-14, -24), "C602.1").pw((-26, -24), "+3V3").gnd("C601.2", "C602.2")
a.w("J601.22", (-4, 14), (4, 14), "J601.25").w("J601.12", (0, 14)).gnd((0, 14))
a.w("J601.24", "R601.1").p("R601", "47R", 22, -8, 90).w("R601.2", (30, -8)).pw((30, -8), "VSW")
a.w("J601.23", (14, -6), (14, 0), (24, 0), "Q601.3").p("Q601", "NMOS", 26, 6, mirror="y", text="left").gnd("Q601.2")
a.w("Q601.1", (34, 6), (40, 6)).p("R602", "100k", 34, 10).w((34, 6), "R602.1").gnd("R602.2").l((40, 6), "TFT.BL")
ifd = iface([("TFT", ["SCLK", "MOSI", "CS", "DC", "RST", "BL"])], [])
out("display", "Display", "EastRising ER-TFT013-1 panel plugs into J601; backlight dimmed by PWM",
    [a, ifd],
    ["1. J601 pad n is panel pin 25 - n: the tail folds under the panel and enters the connector from the front.",
     "2. IM1/2 high selects the 4-wire serial interface; the unused parallel bus is grounded.",
     "3. R601 sets about 28 mA backlight current at 4.3 V and 13 mA at 3.6 V.",
     "4. R602 keeps the backlight off until the firmware starts."],
    NC_PWR + [BUSNC[2]], paper="A4")
print("plans written")

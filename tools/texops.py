"""Which textures of a basic build are generated on the console from stock pixels, and how
(op ids match source/core/texops.h). Everything else in a BNTX ships in the pack's delta."""
OVL = ('OvlBluetooth_32^t', 'OvlBluetooth_64^t', 'OvlCtrlUnknown_64^t', 'OvlIcoBtnHomeBan_64^t',
       'OvlIcoBtnShotBan_64^t', 'OvlIcoBtnZoomBan_64^t', 'OvlIcoHeadPhoneMute_64^t',
       'OvlIcoHeadPhone_64^t', 'OvlIcoHearingProtection_64^t', 'OvlIcoPlayTimer_64^t',
       'OvlIcoSoundL_64^t', 'OvlIcoSoundMuteUSB_64^t', 'OvlIcoSoundMute_64^t',
       'OvlIcoSoundUSB_64^t', 'OvlIcoX_32^t')
OPS = {**{n: 1 for n in OVL},
       'IcoGameCardIn_64^s': 2, 'IcoGameCardOut_64^s': 2,
       'EffectLaunch_00^t': 3,
       'RdtStartVgcCircle^s': 4,
       'SetMiiLogo^o': 5, 'SetAmiiboLogo^o': 6}

# Pro icons: pixels drawn from the user's successor icons, filled on the console by
# source/core/ns2art.c (op 16). Atlases: (columns of 64 x 64 cells, the cells drawn from them);
# None: the whole texture. Must match ns2art_texture().
TEXOP_NS2 = 16
TEXOP_HUD = 17                # HUD digit atlas: the template holds 2on1-ui's correction, the console adds its rendering
HUD_TEX = 'OceanFontNumL^d'
NS2 = {'RdtIcoCtrl_00^s': (2, [0]), 'RdtIcoPvr_00^s': (4, [0]), 'RdtIcoNews_00_Home^s': (4, [0, 14, 15]),
       'RdtIcoHomeVgc^s': (4, range(15)), 'RdtIcoPwrForm^s': (4, range(11)), 'RdtIcoShop^s': (2, range(6)),
       'RdtIcoHomeSplayFrame^s': (4, range(23)),
       **{n: None for n in ('RdtIcoLR_00^s', 'IcoSet_64^t', 'IcoCtrl_64^t', 'IcoAlbm_64^t', 'EntIcoNews_00^s',
                            'IcoGameCard_P_In^w', 'IcoGameCard_P_Out^w', 'IcoGameCard_P_InLine^t',
                            'IcoGameCard_P_OutLine^t', 'IcoGameCard_P_OutDashLine^t')}}

# Pro features a full build adds (bit masks; source/core/install.h PRO_*): which full-build
# changes belong to which. Everything the full build changes that is not HUD is icons.
PRO_ICONS, PRO_HUD = 1, 2
def hud_member(name):
    return name.split('/')[-1] in ('Hud.bflyt', 'HudBatteryNum.bflyt', 'HudTime.bflyt')
def hud_texture(name):
    return name.startswith('OceanFont')

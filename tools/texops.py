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

"""Resource allowlist used by the Relink Switch Axe stage."""
LANGUAGES=('chS','chT','eng','fre','ger','ita','spa')
FILES=('arc/forge/rise_base_wire.arc','arc/forge/rise_sa_audio.arc','arc/player/quest/w08.arc',
       *(f'arc/weapon/w08/g{g:02}.arc' for g in (2,3,4,5,6,7,9,10,20)),
       *(f'{lang}/arc/village/common_{lang}.arc' for lang in LANGUAGES))

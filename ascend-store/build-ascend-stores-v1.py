"""Builds every store package from ascend.html, all stamped with the same version number.
The version comes from ASCEND_VERSION in ascend.html.
  itch/ascend-itch-VERSION.zip             itch.io, Newgrounds, Etsy, Gumroad, Shopify, Game Jolt
  ascend-facebook/ascend-facebook-VERSION.zip and the one download kit with its artwork
  ascend-steam/app                          Steam desktop build
Run from the repo root: python3 ascend-store/build-ascend-stores-v1.py"""
import os, re, zipfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = open(os.path.join(root, 'ascend.html'), encoding='utf-8').read()
api = open(os.path.join(root, 'ascend-api-v1.json'), encoding='utf-8').read()
VERSION = re.search(r"const ASCEND_VERSION = '(v[\d.]+)'", src).group(1)
assert 'CURRENT BUILD : ' + VERSION + ' ' in src, 'version in the header and in ASCEND_VERSION do not match'
# The mini display flasher needs files that only live on the site, so store builds hide its button.
hide_mini = '<style>#miniBtn,#miniLbl{display:none!important}</style>\n'
hide_donate = hide_mini + '<style>.mtg-donate{display:none!important}</style>\n'

def pack(path, files):
    # fixed timestamps, so the same game always gives the same zip
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for name, data in files:
            z.writestr(zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)

# The web stores all take the same zip.
itch = os.path.join(root, 'itch', 'ascend-itch-' + VERSION + '.zip')
pack(itch, [('index.html', src.replace('</head>', hide_mini + '</head>', 1)), ('ascend-api-v1.json', api)])

# Facebook Instant Games: SDK loaded first, game starts after FBInstant says go.
fb_head = (hide_donate +
  '<script src="https://connect.facebook.net/en_US/fbinstant.8.0.js"></script>\n'
  '<script>\n'
  'window.addEventListener("load",function(){\n'
  '  if(!window.FBInstant)return;\n'
  '  FBInstant.initializeAsync().then(function(){\n'
  '    FBInstant.setLoadingProgress(100);\n'
  '    return FBInstant.startGameAsync();\n'
  '  }).catch(function(e){console.log("FBInstant",e)});\n'
  '});\n'
  '</script>\n')
fb_html = src.replace('</head>', fb_head + '</head>', 1)
fb_dir = os.path.join(root, 'ascend-facebook')
zpath = os.path.join(fb_dir, 'ascend-facebook-' + VERSION + '.zip')
pack(zpath, [('index.html', fb_html), ('ascend-api-v1.json', api),
             ('fbapp-config.json', open(os.path.join(fb_dir, 'fbapp-config.json'), encoding='utf-8').read())])
media = os.path.join(fb_dir, 'media')
kit = os.path.join(fb_dir, 'ascend-facebook-kit-' + VERSION + '.zip')
pack(kit, [(os.path.basename(zpath), open(zpath, 'rb').read())] +
          [(f, open(os.path.join(media, f), 'rb').read()) for f in sorted(os.listdir(media))])

# Steam: Electron app folder; the game page sits in app/.
st_app = os.path.join(root, 'ascend-steam', 'app')
os.makedirs(st_app, exist_ok=True)
open(os.path.join(st_app, 'index.html'), 'w', encoding='utf-8').write(src.replace('</head>', hide_donate + '</head>', 1))
open(os.path.join(st_app, 'ascend-api-v1.json'), 'w', encoding='utf-8').write(api)
pkg_path = os.path.join(root, 'ascend-steam', 'package.json')
pkg = open(pkg_path, encoding='utf-8').read()
num = VERSION[1:] + '.0' * (2 - VERSION.count('.'))
open(pkg_path, 'w', encoding='utf-8', newline='\n').write(re.sub(r'"version": "[^"]*"', '"version": "' + num + '"', pkg, count=1))
print('built', VERSION, itch, zpath, kit, st_app)

"""Builds the Facebook Instant Games zip and the Steam desktop app folder from ascend.html.
Run from the repo root: python3 ascend-store/build-ascend-stores-v1.py"""
import os, re, shutil, zipfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = open(os.path.join(root, 'ascend.html'), encoding='utf-8').read()
api = open(os.path.join(root, 'ascend-api-v1.json'), encoding='utf-8').read()
hide_donate = '<style>.mtg-donate{display:none!important}</style>\n'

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
zpath = os.path.join(fb_dir, 'ascend-facebook-v1.zip')
with zipfile.ZipFile(zpath, 'w', zipfile.ZIP_DEFLATED) as z:
    z.writestr('index.html', fb_html)
    z.writestr('ascend-api-v1.json', api)
    z.write(os.path.join(fb_dir, 'fbapp-config.json'), 'fbapp-config.json')

# Steam: Electron app folder; the game page sits in app/.
st_app = os.path.join(root, 'ascend-steam', 'app')
os.makedirs(st_app, exist_ok=True)
open(os.path.join(st_app, 'index.html'), 'w', encoding='utf-8').write(src.replace('</head>', hide_donate + '</head>', 1))
open(os.path.join(st_app, 'ascend-api-v1.json'), 'w', encoding='utf-8').write(api)
print('built', zpath, 'and', st_app)

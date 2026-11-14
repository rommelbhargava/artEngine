"""Opt-in Downtown West test: neural sky plus wind, clouds and all RT paths."""
import argparse,json,subprocess,sys,shutil
from pathlib import Path
from PIL import Image
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--settings');args=p.parse_args()
out=root/'out/captures/neural-sky-city';out.mkdir(parents=True,exist_ok=True)
settings=json.loads(Path(args.settings).read_text(encoding='utf-8-sig')) if args.settings else {}
settings.setdefault('sky',{}).update(enabled=True,model=1,turbidity=2,clouds=True)
file=out/'input-settings.json';file.write_text(json.dumps(settings))
subprocess.run([sys.executable,str(root/'tests/tree_wind_city_check.py'),'--settings',str(file)],cwd=root,check=True)
source=root/'out/captures/tree-wind-city'
text=(source/'spin.log').read_text();assert 'Sky model: MLDSM neural, enabled=1' in text
saved=json.loads((source/'test-settings.json').read_text());assert saved['sky']['model']==1 and saved['sky']['clouds']
for name in ('spin.log','spin.ppm','test-settings.json'):shutil.copyfile(source/name,out/name)
Image.open(out/'spin.ppm').save(out/'spin.png')
print('Neural sky + clouds + fog + all ray paths and wind passed city rotation:',out)

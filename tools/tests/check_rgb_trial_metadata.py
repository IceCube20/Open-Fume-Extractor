"""Check real preprocessor selection of trial firmware names, including profiler OFF."""
import importlib.util
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('rgb_trial', ROOT / 'tools/benchmarks/prepare_rgb_render_trial.py')
trial = importlib.util.module_from_spec(spec)
spec.loader.exec_module(trial)
database = ROOT / 'tools/tests/build-checks/rgb-direct-trial/build/compile_commands.json'
compiler = json.loads(database.read_text(encoding='utf-8-sig'))[0]['arguments'][0]
if not Path(compiler).exists():
    compiler += '.exe'
for scheduled, copy_trial, pipeline, diagnostics, version in ((False, False, False, 1, '1.4.73RC-DeferredTrial'),
                                        (True, False, False, 0, '1.4.74RC-ScheduleTrial'),
                                        (True, False, False, 1, '1.4.74RC-ScheduleTrial'),
                                        (True, True, False, 0, '1.4.75RC-CopyTrial'),
                                        (True, True, True, 0, '1.4.76RC-PipelineTrial')):
    sketch = trial.generated_files(deferred=True, scheduled=scheduled, copy_trial=copy_trial, pipeline=pipeline)['DisplayRgbRenderTrial.ino'].decode()
    block = sketch[sketch.index('#ifndef OFE_STR_HELPER'):sketch.index('static const uint8_t FW_MAJOR')]
    source = ('#define OFE_RGB_RENDER_DIAGNOSTICS ' + str(diagnostics) + '\n'
              '#define OFE_RGB_SCHEDULED_SYNC ' + str(int(scheduled)) + '\n' + block +
              '\nconst char expected_version[] = OFE_MODULE_FW_VERSION;\n')
    output = subprocess.run([compiler, '-E', '-P', '-x', 'c++', '-'], input=source,
                            capture_output=True, text=True, check=True, timeout=30).stdout
    literals = re.findall(r'"[^"\n]*"', output)
    actual = ''.join(json.loads(s) for s in literals)
    if actual != version:
        raise RuntimeError('Firmware name mismatch: ' + actual + ' != ' + version)
    print('PASS: actual preprocessor metadata ' + version + ', diagnostics=' + str(diagnostics), flush=True)

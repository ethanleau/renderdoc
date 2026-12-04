"""Capture real DXR workloads and assert replay matches the GPU's original AS-size readback."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
CASES = ('reuse', 'fresh', 'chain', 'active', 'reverse', 'forward', 'reset', 'release',
         'abandon', 'end-frame', 'rewind', 'transitive')


def run(command, log, env=None):
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    with log.open('wb') as output:
        completed = subprocess.run([str(a) for a in command], stdout=output,
                                   stderr=subprocess.STDOUT, env=env, startupinfo=startup,
                                   timeout=90)
    if completed.returncode:
        raise RuntimeError('{} exited {} (see {})'.format(command[0], completed.returncode, log))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bin-dir', type=Path, default=ROOT / 'x64/Release')
    parser.add_argument('--probe', type=Path, required=True)
    parser.add_argument('--output', type=Path, default=ROOT / 'util/test/artifacts/as-ordering' /
                        datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
    parser.add_argument('--cases', nargs='+', choices=CASES, default=CASES)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=False)
    binaries = args.bin_dir.resolve()
    cli = binaries / 'yeecapturecmd.exe'
    replay = binaries / 'qyeecapture.exe'
    dll = binaries / 'yeecapture.dll'
    for path in (cli, replay, dll, args.probe):
        if not path.is_file():
            raise FileNotFoundError(path)
    results = {'dll_sha256': hashlib.sha256(dll.read_bytes()).hexdigest(), 'cases': []}
    for case in args.cases:
        case_dir = out / case
        case_dir.mkdir()
        prefix = case_dir / 'frame'
        native_result = case_dir / 'native.json'
        run([cli, 'capture', '-w', '-c', prefix, args.probe.resolve(), prefix, case,
             native_result], case_dir / 'capture-cli.log')
        native = json.loads(native_result.read_text())
        native_log = Path(str(native_result) + '.log').read_text(encoding='utf-8', errors='replace')
        if 'D3D12_AS_ORDER policy=queue-dependencies-v1' not in native_log:
            raise RuntimeError('{}: capture DLL did not report the AS ordering policy'.format(case))
        if 'D3D12_AS_ORDER policy=queue-dependencies-v1 result=' in native_log:
            raise RuntimeError('{}: capture reported an AS metadata failure'.format(case))
        if not native['captured'] or native['nativeSize'] <= 0:
            raise RuntimeError('{}: no successful native capture/readback'.format(case))
        captures = list(case_dir.glob('frame*.rdc'))
        if len(captures) != 1:
            raise RuntimeError('{}: expected one RDC'.format(case))
        config = {'capture': str(captures[0]), 'expected': native['nativeSize'],
                  'result': str(case_dir / 'replay.json'), 'log': str(case_dir / 'replay.log'),
                  'captureLog': str(case_dir / 'capture.log')}
        config_path = case_dir / 'config.json'
        config_path.write_text(json.dumps(config), encoding='utf-8')
        env = os.environ.copy()
        env['YEECAPTURE_AS_TEST_CONFIG'] = str(config_path)
        run([replay, '--python', HERE / 'check_replay.py'], case_dir / 'replay-cli.log', env)
        result = json.loads(Path(config['result']).read_text())
        if not result['ok']:
            raise RuntimeError('{}: {}'.format(case, result))
        results['cases'].append({'case': case, 'native': native['nativeSize'],
                                 'replay': result['actual'], 'ok': True})
        (out / 'results.json').write_text(json.dumps(results, indent=2), encoding='utf-8')
        print('{}: native={} replay={} PASS'.format(case, native['nativeSize'], result['actual']),
              flush=True)


if __name__ == '__main__':
    main()

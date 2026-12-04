"""Executed by qyeecapture --python; run.py provides YEECAPTURE_AS_TEST_CONFIG."""
import json
import os
import struct
import traceback

import renderdoc as rd

with open(os.environ['YEECAPTURE_AS_TEST_CONFIG'], encoding='utf-8') as f:
    config = json.load(f)

report = {'ok': False, 'expected': config['expected']}
capture = None
controller = None
try:
    rd.SetDebugLogFile(config['log'])
    capture = rd.OpenCaptureFile()
    status = capture.OpenFile(config['capture'], '', None)
    if status != rd.ResultCode.Succeeded:
        raise RuntimeError('OpenFile: ' + str(status))
    capture_log = ''
    for index in range(capture.GetSectionCount()):
        if capture.GetSectionProperties(index).type == rd.SectionType.EmbeddedLogfile:
            capture_log += bytes(capture.GetSectionContents(index)).decode('utf-8', errors='replace')
    with open(config['captureLog'], 'w', encoding='utf-8') as f:
        f.write(capture_log)
    status, controller = capture.OpenCapture(rd.ReplayOptions(), None)
    if status != rd.ResultCode.Succeeded:
        raise RuntimeError('OpenCapture: ' + str(status))

    def actions(items):
        for item in items:
            yield item
            for child in actions(item.children):
                yield child

    last_event = max(a.eventId for a in actions(controller.GetRootActions()))
    controller.SetFrameEvent(last_event, True)
    matches = [r for r in controller.GetResources() if r.name == 'Postbuild readback']
    if len(matches) != 1:
        raise RuntimeError('Expected exactly one Postbuild readback resource')
    data = bytes(controller.GetBufferData(matches[0].resourceId, 0, 8))
    if len(data) != 8:
        raise RuntimeError('Truncated AS size readback')
    actual = struct.unpack('<Q', data)[0]
    report['actual'] = actual
    if actual != config['expected']:
        raise RuntimeError('AS size differs: native={} replay={}'.format(config['expected'], actual))
    report['ok'] = True
except BaseException:
    report['error'] = traceback.format_exc()
finally:
    if controller is not None:
        controller.Shutdown()
    if capture is not None:
        capture.Shutdown()
    with open(config['result'], 'w', encoding='utf-8') as f:
        json.dump(report, f, indent=2)
os._exit(0 if report['ok'] else 1)

"""Small regression tests for source rewriting. Offline and dependency-free."""
import importlib.util
from pathlib import Path
import tempfile
import unittest
import json

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("transparency_port", ROOT / "apply_port.py")
port = importlib.util.module_from_spec(spec)
spec.loader.exec_module(port)

# Function copied from the relevant upstream main.cpp lines inspected 2026-10-31.
SOURCE = '''bool ovrManagerPassthroughRequested = false;
bool ovrManagerStateCaptured = false;
bool originalOvrManagerPassthroughEnabled = false;
bool eyeFovAlphaModeStateCaptured = false;
bool originalEyeFovAlphaModeEnabled = false;
bool ovrManagerTargetLogged = false;
bool lastOvrManagerTarget = false;
bool lastEyeFovAlphaTarget = false;

void SetOvrManagerPassthroughEnabled(bool enabled) {
  if (!enabled && !ovrManagerPassthroughRequested) {
    return;
  }
  bool targetState = enabled;
  bool eyeFovAlphaTarget = enabled;
  auto manager = FindOvrManager();
  bool hasManager = manager;
  if (manager) {
    if (enabled && !ovrManagerStateCaptured) {
      originalOvrManagerPassthroughEnabled = manager->__cordl_internal_get_isInsightPassthroughEnabled();
      ovrManagerStateCaptured = true;
    } else if (!enabled && ovrManagerStateCaptured) {
      targetState = originalOvrManagerPassthroughEnabled;
    }
    manager->__cordl_internal_set_isInsightPassthroughEnabled(targetState);
  }

  if (enabled && !eyeFovAlphaModeStateCaptured) {
    originalEyeFovAlphaModeEnabled = ::GlobalNamespace::OVRManager::get_eyeFovPremultipliedAlphaModeEnabled();
    eyeFovAlphaModeStateCaptured = true;
  } else if (!enabled && eyeFovAlphaModeStateCaptured) {
    eyeFovAlphaTarget = originalEyeFovAlphaModeEnabled;
  }
  ::GlobalNamespace::OVRManager::set_eyeFovPremultipliedAlphaModeEnabled(eyeFovAlphaTarget);
  ::GlobalNamespace::OVRManager::UpdateInsightPassthrough(targetState);
  ovrManagerPassthroughRequested = enabled;
  if (!ovrManagerTargetLogged || lastOvrManagerTarget != targetState || lastEyeFovAlphaTarget != eyeFovAlphaTarget) {
    ovrManagerTargetLogged = true;
    lastOvrManagerTarget = targetState;
    lastEyeFovAlphaTarget = eyeFovAlphaTarget;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "OVRManager passthrough target=%d alphaTarget=%d manager=%d original=%d originalAlpha=%d", targetState,
                        eyeFovAlphaTarget, hasManager, originalOvrManagerPassthroughEnabled, originalEyeFovAlphaModeEnabled);
    PaperLogger.info("OVRManager passthrough target={}, alphaTarget={}, manager={}, original={}, originalAlpha={}", targetState, eyeFovAlphaTarget, hasManager,
                     originalOvrManagerPassthroughEnabled, originalEyeFovAlphaModeEnabled);
  }
  if (!enabled) {
    ovrManagerStateCaptured = false;
    eyeFovAlphaModeStateCaptured = false;
  }
}

void SetPassthroughVisible(bool visible) {
  SetOvrManagerPassthroughEnabled(visible);
}
'''


class PortTests(unittest.TestCase):
    def test_port_source(self):
        updated = port.port_source(SOURCE)
        self.assertIn('OVRManager::UpdateInsightPassthrough(targetState);', updated)
        self.assertIn('void SetPassthroughVisible(bool visible)', updated)
        self.assertNotIn('get_eyeFovPremultipliedAlphaModeEnabled', updated)
        self.assertNotIn('lastEyeFovAlphaTarget', updated)

    def test_idempotent(self):
        one = port.port_source(SOURCE)
        self.assertEqual(one, port.port_source(one))

    def test_spacing_tolerance(self):
        modified = SOURCE.replace('  if (enabled && !eyeFovAlphaModeStateCaptured) {', '    if ( enabled && !eyeFovAlphaModeStateCaptured ) {')
        self.assertIn('OVRManager::UpdateInsightPassthrough', port.port_source(modified))

    def test_missing_function_fails_closed(self):
        with self.assertRaises(ValueError):
            port.port_source(SOURCE.replace('void SetPassthroughVisible', 'void RenamedFunction'))

    def test_json_port(self):
        qpm = {'info': {'version':'0.1.0'}, 'workspace': {}, 'dependencies': [{'id': 'bs-cordl', 'versionRange': '^4006.0.0'}]}
        self.assertEqual(port.port_qpm(qpm)['dependencies'][0]['versionRange'], '^4503.0.0')


if __name__ == '__main__':
    unittest.main()

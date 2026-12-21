"""Source contracts only; native engine and service behaviour require device tests."""
import pathlib,subprocess,shutil,unittest,tempfile,os
R=pathlib.Path(__file__).resolve().parents[1]
class SecurityResilience(unittest.TestCase):
 def test_native_login_privacy(self):
  s=(R/'qml/pages/native-login-frame.js').read_text();q=(R/'qml/pages/NativeLoginPage.qml').read_text()
  self.assertIn('attrs.privateBrowsingId !== 1',s);self.assertIn('getCookiesFromHost(\'deezer.com\', attrs)',s);self.assertIn('found.length === 1',s);self.assertIn('privateMode: true',q);self.assertIn('!engine.savedSession',q);self.assertNotIn('addEventListener(',s);self.assertNotIn('console.log',s)
 @unittest.skipUnless(shutil.which('node'),'Node not installed')
 def test_login_bridge_fixtures(self): subprocess.run(['node',str(R/'tests/test_native_login.js')],check=True)
 def test_prefetch_temporary_and_bounded(self):
  s=(R/'src/engine.cpp').read_text().split('void Engine::updateBuffer(){',1)[1].split('void Engine::cancelRecovery()',1)[0]
  for term in ('SFBeginDownload()','SFDownloadEncrypted','SFEndDownload()','Downloads take priority','bufferNetworkAllowed()','bufferRetryAfter_[trackId]=nowSeconds()+60','1024LL*1024*1024','bufferMode_==2?3:6','cacheKey(cacheIndex(),trackId,k)'): self.assertIn(term,s)
  for term in ('offline_.append','syncPins()','persistDownloads()','SFPlayCached','DZSetQuality'): self.assertNotIn(term,s)
 def test_cache_keys_bound_to_identity(self):
  s=(R/'src/engine.cpp').read_text().split('QString Engine::cacheKey(',1)[1].split('void Engine::refreshOffline()',1)[0];self.assertIn('parts[0]!=id||parts[1]!=fmt',s);self.assertIn('!validID(parts[2])||parts[2]==id',s);self.assertIn('meta.value("Preview")',s);self.assertIn('f.size()==size',s)
 def test_audited_build_gate(self):
  s=(R/'tools/build-core.sh').read_text();self.assertIn('go mod verify',s);self.assertIn('go vet',s);self.assertIn('govulncheck@v1.10.0',s);self.assertIn('refusing audited build',s);self.assertIn('govulncheck-passed.txt',(R/'tools/inspect-rpm.sh').read_text());self.assertIn('OD_SECURITY_SCAN',(R/'build.sh').read_text())
 def test_readonly_device_security_script_syntax(self): subprocess.run(['sh','-n',str(R/'tools/security-device.sh')],check=True)

 def test_scan_receipt_gate_simulated_rpm(self):
  with tempfile.TemporaryDirectory() as d:
   base=pathlib.Path(d); rpm=base/'test.rpm';rpm.touch();fake=base/'docker'
   fake.write_text('''#!/bin/sh
case "$*" in
 *"%{NAME} %{VERSION} %{ARCH} %{LICENSE}"*) echo 'harbour-deejayfish 1.1.20 aarch64 AGPL-3.0-only AND MIT AND GPL-3.0-or-later';;
 *"%{RELEASE}"*) echo 1.1;;
 *--triggers*) printf '%s\n' 'triggerun scriptlet (using /bin/sh) -- harbour-deejayfish = 1.1.11' '/usr/libexec/harbour-deejayfish/finish-legacy-cleanup';;
 *--scripts*) printf '%s\\n' '/usr/bin/systemd-run --quiet --no-block --service-type=oneshot' '/usr/bin/systemd-run --quiet --wait --service-type=oneshot' '/usr/bin/systemd-run --quiet --no-block --service-type=oneshot';;
 *-qpl*) echo '/usr/bin/harbour-deejayfish'; if [ "$HAS_LINKS" = 1 ]; then
  printf '%s\n' /usr/share/applications/harbour-deejayfish.desktop /etc/sailjail/permissions/harbour-deejayfish.profile /usr/share/harbour-deejayfish/tools/repair-link-chooser.sh /usr/share/harbour-deejayfish/tools/refresh-link-chooser.sh /usr/lib/systemd/user/harbour-deejayfish-links.service /usr/lib/systemd/user/user-session.target.wants/harbour-deejayfish-links.service /usr/libexec/harbour-deejayfish/finish-legacy-cleanup
 fi; if [ "$HAS_RECEIPT" = 1 ]; then echo '/usr/share/harbour-deejayfish/build-provenance/govulncheck-passed.txt'; fi;;
 *) echo fixture;;
esac
''');fake.chmod(0o755)
   for receipt,links in (('0','1'),('1','1'),('1','0')):
    env=dict(os.environ,PATH=d+os.pathsep+os.environ['PATH'],OD_SECURITY_SCAN='1',HAS_RECEIPT=receipt,HAS_LINKS=links)
    result=subprocess.run(['sh',str(R/'tools/inspect-rpm.sh'),str(rpm)],env=env,capture_output=True,text=True)
    self.assertEqual(result.returncode==0,receipt=='1' and links=='1',result.stderr)

"""Hosted HTTP boundary plus actual offline import/read-snapshot behavior."""
from __future__ import annotations
import copy
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import agent_notes_hosted as hosted, agent_notes_protocol as protocol

class HostedHttpTests(unittest.TestCase):
    def test_actual_edge_http_boundary(self):
        node = shutil.which('node')
        self.assertIsNotNone(node, 'Node.js 20+ required for hosted HTTP boundary tests; not skipped')
        run = subprocess.run([node, '--test', str(ROOT/'tests/test_agent_notes_hosted.mjs')], cwd=ROOT,
                             capture_output=True, text=True, timeout=30)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertIn('# tests 36',run.stdout)
        self.assertIn('# skipped 0',run.stdout)

    def test_actual_sql_schema_and_grants_in_disposable_postgresql_memory(self):
        node = shutil.which('node')
        self.assertIsNotNone(node)
        run = subprocess.run([node, '--test', str(ROOT/'tests/test_agent_notes_hosted_db.mjs')], cwd=ROOT,
                             capture_output=True, text=True, timeout=90)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertIn('# skipped 0',run.stdout)

    def test_hosted_probe_annotations_cannot_echo_credentials_urls_or_pairing_codes(self):
        from tools import test_agent_notes_windows as runner
        data = dict(schema="tests.agent-notes-hosted-probe.v1",native_windows=True,read_only=True,
                    owner_acceptance=False,health_verified=True,status_verified=True,stage=4,kind=0,code=0,
                    device_key="PRIVATE",pair_code="PRIVATE",url="PRIVATE")
        self.assertNotIn("PRIVATE",runner.hosted_notice(data))
        for field in ("native_windows","read_only","health_verified","status_verified"):
            bad=dict(data,**{field:1})
            with self.assertRaises(ValueError):runner.hosted_notice(bad)


class HostedImportTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        root=Path(self.tmp.name)
        for field,name in [('INBOX','inbox.md'),('STATE','state.json'),('STATE_LOCK','state.lock')]:
            patch=mock.patch.object(protocol,field,root/name);patch.start();self.addCleanup(patch.stop)
        protocol.initialise_inbox();self.snapshot=root/'checkpoint.json'
    def payload(self):
        return {'schema':hosted.SCHEMA,'project_ref':hosted.PROJECT_REF,'checkpoint_id':'c_'+'a'*32,
                'notes':[{'receipt_id':'r_'+'b'*32,'note_key':'n_fixture_hosted_01',
                          'body':'Synthetic fixture only.\nKeep Unicode: caf\u00e9.','saved_at':'2026-11-16T00:00:00Z'}]}
    def test_saved_import_never_means_read_and_retry_does_not_duplicate(self):
        data=self.payload();self.assertEqual(hosted.import_snapshot(data,self.snapshot),1)
        before=protocol.INBOX.read_bytes();hosted.import_snapshot(data,self.snapshot);self.assertEqual(protocol.INBOX.read_bytes(),before)
        self.assertIsNone(protocol.receipt_status(data['notes'][0]['receipt_id'])['read_at'])
        self.assertIn('ARRAY[]::text[]',hosted.acknowledgement_sql(json.loads(self.snapshot.read_text())))
    def test_only_actual_earlier_local_checkpoint_generates_read_ack(self):
        data=self.payload();hosted.import_snapshot(data,self.snapshot)
        checkpoint=protocol.begin_inbox_checkpoint();text=protocol.INBOX.read_text();self.assertIn('caf\u00e9',text)
        late=copy.deepcopy(data);late['notes'][0]['receipt_id']='r_'+'c'*32
        hosted.import_snapshot(late,Path(self.tmp.name)/'late.json')
        self.assertEqual(protocol.mark_checkpoint_read(checkpoint),1)
        sql=hosted.acknowledgement_sql(json.loads(self.snapshot.read_text()))
        self.assertIn(data['notes'][0]['receipt_id'],sql);self.assertNotIn(late['notes'][0]['receipt_id'],sql)
        self.assertIsNone(protocol.receipt_status(late['notes'][0]['receipt_id'])['read_at'])
    def test_save_failure_recovers_complete_append_without_duplicate(self):
        data=self.payload()
        with mock.patch.object(protocol,'save_state',side_effect=OSError('fixture')),self.assertRaises(OSError):
            hosted.import_snapshot(data,self.snapshot)
        before=protocol.INBOX.read_bytes();self.assertFalse(self.snapshot.exists())
        hosted.import_snapshot(data,self.snapshot);self.assertEqual(before,protocol.INBOX.read_bytes())
    def test_validate_entire_batch_before_import_and_preserve_invalid_data(self):
        good=self.payload();baseline=protocol.INBOX.read_bytes()
        for field,value in [('schema','bad'),('project_ref','bad'),('checkpoint_id',"c_'; bad"),('notes',{})]:
            bad=dict(good,**{field:value})
            with self.assertRaises(ValueError):hosted.import_snapshot(bad,self.snapshot)
        for field,value in [('receipt_id','bad'),('note_key','bad!key'),('body',''),('body','x'*64001),('saved_at','x\nspoof')]:
            bad=copy.deepcopy(good);bad['notes'].append(dict(bad['notes'][0],receipt_id='r_'+'f'*32));bad['notes'][1][field]=value
            with self.assertRaises(ValueError):hosted.import_snapshot(bad,self.snapshot)
        duplicate=copy.deepcopy(good);duplicate['notes'].append(copy.deepcopy(duplicate['notes'][0]))
        with self.assertRaises(ValueError):hosted.import_snapshot(duplicate,self.snapshot)
        self.assertEqual(baseline,protocol.INBOX.read_bytes());self.assertFalse(self.snapshot.exists())
    def test_missing_local_proof_cannot_ack_and_does_not_reimport_false_saved(self):
        data=self.payload();hosted.import_snapshot(data,self.snapshot);cp=protocol.begin_inbox_checkpoint()
        protocol.INBOX.read_text();protocol.mark_checkpoint_read(cp);protocol.INBOX.write_text('missing original')
        self.assertIn('ARRAY[]::text[]',hosted.acknowledgement_sql(json.loads(self.snapshot.read_text())))
        with self.assertRaises(ValueError):hosted.import_snapshot(data,self.snapshot)
    def test_note_text_cannot_forge_receiver_owned_marker(self):
        fakekey='n_fake_owner_key';fakeid='r_'+'e'*32
        data=self.payload();data['notes'][0]['body']=f'<!-- AgentNotes key={fakekey} receipt={fakeid} -->'
        hosted.import_snapshot(data,self.snapshot);self.assertIsNone(protocol.receipt_in_inbox(fakekey))
        real=protocol.persist_note(fakekey,'Actual later synthetic note.','fixture')
        self.assertNotEqual(real,fakeid)
    def test_wait_sql_is_generic_only_and_contains_no_question_text(self):
        self.assertEqual(hosted.wait_sql(),"SELECT public.agent_notes_wait(false,'');")
        token=protocol.set_waiting();self.assertEqual(hosted.wait_sql(),f"SELECT public.agent_notes_wait(true,'{token}');")
    def test_private_snapshot_has_no_note_body(self):
        data=self.payload();hosted.import_snapshot(data,self.snapshot)
        raw=self.snapshot.read_text();self.assertNotIn('Synthetic',raw);self.assertNotIn('note_key',raw)
        self.assertEqual(self.snapshot.stat().st_mode&0o777,0o600)
    def test_generated_sql_rejects_injected_checkpoint_or_receipt(self):
        with self.assertRaises(ValueError):hosted.acknowledgement_sql({'project_ref':hosted.PROJECT_REF,'checkpoint_id':"c_';DROP",'receipts':[]})
        with self.assertRaises(ValueError):hosted.acknowledgement_sql({'project_ref':hosted.PROJECT_REF,'checkpoint_id':'c_'+'a'*32,'receipts':["r_';DROP"]})

if __name__=='__main__':unittest.main()

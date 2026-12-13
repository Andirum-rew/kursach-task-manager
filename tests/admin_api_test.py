import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
import unittest
from urllib.error import HTTPError
from urllib.request import Request, urlopen


class AdminApiTest(unittest.TestCase):
    def setUp(self):
        data = tempfile.TemporaryDirectory()
        self.addCleanup(data.cleanup)
        self.data = data.name
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            self.port = listener.getsockname()[1]
        self.server = None
        self.addCleanup(self.stop)

    def stop(self):
        if self.server is not None:
            self.server.terminate()
            self.server.wait(timeout=10)
            self.server = None

    def start(self, owner=''):
        self.stop()
        self.server = subprocess.Popen([
            SERVER, '--host', '127.0.0.1', '--port', str(self.port), '--data', self.data,
        ], env={**os.environ, 'TASK_MANAGER_OWNER_LOGIN': owner})
        for _ in range(100):
            if self.server.poll() is not None:
                self.fail('Server exited at startup')
            try:
                self.call('GET', '/auth/me', 401)
                return
            except OSError:
                time.sleep(0.05)
        self.fail('Server did not start')

    def call(self, method, path, expected, cookie='', body=None):
        request = Request(f'http://127.0.0.1:{self.port}/api{path}', method=method,
                          headers={'Cookie': cookie, 'Content-Type': 'application/json'},
                          data=None if body is None else json.dumps(body).encode())
        try:
            response = urlopen(request, timeout=2)
        except HTTPError as error:
            response = error
        with response:
            self.assertEqual(response.code, expected, path)
            data = response.read()
            return json.loads(data) if data else None, response.headers.get('Set-Cookie', '').split(';')[0]

    def register(self, login):
        body = {'login': login, 'password': 'test-password', 'role': 'owner'}
        return self.call('POST', '/auth/register', 201, body=body)[0]['id']

    def login(self, login, role):
        user, cookie = self.call('POST', '/auth/login', 200, body={'login': login, 'password': 'test-password'})
        self.assertEqual(user['role'], role)
        return cookie

    def test_change_credentials_keeps_identity_and_revokes_sessions(self):
        self.start()
        owner_id = self.register('Owner')
        self.register('Other')
        self.start('Owner')
        first = self.login('Owner', 'owner')
        second = self.login('Owner', 'owner')
        self.call('PATCH', '/auth/me', 401, body={'currentPassword': 'test-password', 'login': 'Renamed'})
        self.call('PATCH', '/auth/me', 403, first, {'currentPassword': 'wrong', 'login': 'Renamed'})
        self.call('PATCH', '/auth/me', 409, first, {'currentPassword': 'test-password', 'login': 'oThEr'})
        self.call('PATCH', '/auth/me', 204, first, {'currentPassword': 'test-password', 'login': 'Renamed'})
        self.assertEqual(self.call('GET', '/auth/me', 200, first)[0],
                         {'id': owner_id, 'login': 'Renamed', 'role': 'owner', 'analytics': True})
        self.call('PATCH', '/auth/me', 204, first, {'currentPassword': 'test-password', 'password': 'new-password'})
        self.call('GET', '/auth/me', 401, first)
        self.call('GET', '/auth/me', 401, second)
        self.call('POST', '/auth/login', 401, body={'login': 'Renamed', 'password': 'test-password'})
        self.start('Owner')
        user = self.call('POST', '/auth/login', 200, body={'login': 'Renamed', 'password': 'new-password'})[0]
        self.assertEqual(user, {'id': owner_id, 'login': 'Renamed', 'role': 'owner', 'analytics': True})

    def test_support_visibility_notifications_and_reply(self):
        self.start()
        self.register('Owner')
        admin_id = self.register('Helper')
        self.register('Customer')
        self.register('Other')
        self.start('Owner')
        owner = self.login('Owner', 'owner')
        customer = self.login('Customer', 'user')
        other = self.login('Other', 'user')
        self.call('PUT', f'/admin/users/{admin_id}/admin', 204, owner)
        helper = self.login('Helper', 'admin')
        settings = f'/admin/users/{admin_id}/support'
        self.call('PUT', settings, 403, helper, {'enabled': True})
        self.call('POST', '/support', 400, customer, {'text': 'Please help', 'tag': 'unknown'})
        text = 'Text only: <b>Velnora</b> & "quotes"; apostrophe: \'\nsecond line'
        self.call('POST', '/support', 400, customer, {'text': 'x' * 8001, 'tag': 'account'})
        self.call('POST', '/support', 400, customer, {'text': '\x00', 'tag': 'account'})
        self.call('POST', '/support', 201, customer, {'text': text, 'tag': 'account'})
        self.assertEqual(self.call('GET', '/support', 200, customer)[0]['tickets'][0]['text'], text)
        access = f'/admin/users/{admin_id}/support-tags'
        self.call('PUT', access, 403, helper, {'tags': ['account']})
        self.assertEqual(self.call('GET', '/support', 200, helper)[0]['tickets'], [])
        ticket_id = self.call('GET', '/support', 200, customer)[0]['tickets'][0]['id']
        self.call('PUT', f'/support/{ticket_id}/reply', 404, helper, {'text': 'Out of scope'})
        self.assertEqual(self.call('GET', '/support?count=1', 200, helper)[0]['pending'], 0)
        self.call('PUT', access, 204, owner, {'tags': ['account']})
        self.call('PUT', f'/support/{ticket_id}/tag', 404, helper, {'tag': 'bug'})
        self.assertEqual(self.call('GET', '/support?count=1', 200, helper)[0]['pending'], 1)
        self.call('PUT', settings, 204, owner, {'enabled': False})
        self.call('PUT', access, 204, owner, {'tags': ['account']})
        self.assertEqual(self.call('GET', '/support?count=1', 200, helper)[0]['pending'], 0)
        self.call('PUT', access, 204, owner, {'tags': ['account', 'tasks']})
        self.assertEqual(self.call('GET', '/support?count=1', 200, helper)[0]['pending'], 1)
        self.assertEqual(self.call('GET', '/support', 200, other)[0]['tickets'], [])
        ticket = self.call('GET', '/support', 200, helper)[0]['tickets'][0]
        reply = f'/support/{ticket["id"]}/reply'
        self.call('PUT', reply, 403, other, {'text': 'Not allowed'})
        assignment = f'/support/{ticket_id}/assignee'
        self.call('PUT', assignment, 403, helper, {'adminId': admin_id})
        self.call('PUT', assignment, 204, owner, {'adminId': admin_id})
        self.assertEqual(self.call('GET', '/support', 200, helper)[0]['tickets'][0]['assignee'], 'Helper')
        self.assertNotIn('assignee', self.call('GET', '/support', 200, customer)[0]['tickets'][0])
        self.call('PUT', reply, 204, helper, {'text': 'Solved'})
        self.call('PUT', reply, 204, helper, {'text': 'Follow-up'})
        self.assertEqual(self.call('GET', '/support', 200, customer)[0]['tickets'][0]['reply'], 'Solved\n\nFollow-up')
        self.assertEqual(self.call('GET', '/support?count=1', 200, helper)[0]['pending'], 0)
        self.assertNotIn('audit', self.call('GET', '/support', 200, helper)[0])
        audit = self.call('GET', '/support', 200, owner)[0]['audit']
        self.assertEqual((audit[0]['actor'], audit[0]['ticketId']), ('Helper', ticket_id))
        self.call('PUT', f'/support/{ticket_id}/tag', 204, owner, {'tag': 'bug'})
        self.assertEqual(self.call('GET', '/support', 200, helper)[0]['tickets'], [])

    def test_owner_and_admin_can_delegate(self):
        self.start()
        owner_id = self.register('Owner')
        first_id = self.register('First')
        second_id = self.register('Second')
        self.login('Owner', 'user')
        self.start('owner')
        owner = self.login('Owner', 'owner')
        first = self.login('First', 'user')
        second = self.login('Second', 'user')
        first_path = f'/admin/users/{first_id}/admin'
        second_path = f'/admin/users/{second_id}/admin'
        self.call('GET', '/admin/users', 401)
        self.call('PUT', first_path, 401)
        self.call('GET', '/admin/users', 403, first)
        self.call('PUT', second_path, 403, first)
        self.call('PUT', first_path, 204, owner)
        self.call('PUT', first_path, 204, owner)
        self.assertEqual(self.call('GET', '/auth/me', 200, first)[0]['role'], 'admin')
        self.call('PUT', second_path, 204, first)
        task = self.call('POST', '/tasks', 201, owner, {
            'name': 'Private owner task', 'priority': 1, 'deadline': '2030-01-01',
        })[0]
        self.call('GET', f'/tasks/{task["id"]}', 404, first)
        self.call('PUT', f'/admin/users/{owner_id}/admin', 409, first)
        self.call('PUT', '/admin/users/999/admin', 404, first)
        third_id = self.register('Third')
        self.call('PUT', f'/admin/users/{third_id}/admin', 204, second)
        accounts = self.call('GET', '/admin/users', 200, second)[0]['users']
        self.assertEqual({account['login']: account['role'] for account in accounts},
                         {'Owner': 'owner', 'First': 'admin', 'Second': 'admin', 'Third': 'admin'})
        for account in accounts:
            self.assertEqual(set(account), {'id', 'login', 'role', 'blocked'})
        self.start('Owner')
        self.login('First', 'admin')
        self.login('Second', 'admin')
        third = self.login('Third', 'admin')
        owner = self.login('Owner', 'owner')
        third_path = f'/admin/users/{third_id}/admin'
        self.call('DELETE', third_path, 403, third)
        self.call('DELETE', f'/admin/users/{owner_id}/admin', 409, owner)
        self.call('DELETE', third_path, 204, owner)
        self.call('GET', '/admin/users', 403, third)
        self.call('PUT', first_path, 403, third)
        self.assertEqual(self.call('GET', '/auth/me', 200, third)[0]['role'], 'user')
        self.start('Owner')
        self.login('Third', 'user')


if __name__ == '__main__':
    SERVER = str(Path(sys.argv.pop(1)).resolve())
    unittest.main()

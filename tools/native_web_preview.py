#!/usr/bin/env python3
"""Loopback-only native web review. Public HOST credentials; no device access."""
import argparse
import base64
import http.server
import json
from pathlib import Path
import secrets
import subprocess
import threading
ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--port',type=int,default=8766);parser.add_argument('--worker',default='native-web-worker');args=parser.parse_args()
    if Path(args.worker).name!=args.worker:raise ValueError('Worker must be a workspace build filename')
    worker=ROOT/'.build-tmp'/args.worker
    if not worker.exists():raise RuntimeError('Build the host-only native-web-worker first')
    process=subprocess.Popen([str(worker)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
    lock=threading.Lock();csrf=secrets.token_hex(16);auth='Basic '+base64.b64encode(b'review:host-only').decode()
    def rpc(request):
        with lock:
            process.stdin.write(request+'\n');process.stdin.flush();status,body=process.stdout.readline().split(' ',1);return int(status),json.loads(body)
    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self,*_args):pass
        def reply(self,status,body,mime='application/json'):
            data=body if isinstance(body,bytes) else json.dumps(body).encode();self.send_response(status);self.send_header('Content-Type',mime);self.send_header('Content-Length',str(len(data)));self.send_header('Cache-Control','no-store')
            if status==401:self.send_header('WWW-Authenticate','Basic realm="HOST ONLY native preview"')
            self.end_headers();self.wfile.write(data)
        def allow(self):
            if self.headers.get('Host')!=f'127.0.0.1:{args.port}':self.reply(403,{'error':'Loopback host only'});return False
            if self.headers.get('Authorization')!=auth:self.reply(401,{'error':'HOST login review / host-only'});return False
            return True
        def parsed(self,body=b''):
            raw=(self.requestline+'\r\n'+''.join(k+': '+v+'\r\n' for k,v in self.headers.items())+'\r\n').encode('latin1')+body
            code,data=rpc('PARSE '+raw.hex())
            if code!=200:self.reply(code,{'error':'Native bounded HTTP parser rejected this request','hostOnly':True});return False
            return True
        def do_GET(self):
            if not self.allow():return
            if not self.parsed():return
            if self.path=='/':self.reply(200,(ROOT/'web/native.html').read_bytes(),'text/html; charset=utf-8')
            elif self.path=='/api/session':self.reply(200,{'csrf':csrf,'hostOnly':True})
            elif self.path in ['/api/state','/api/files','/api/preflight']:
                status,data=rpc({'/api/state':'STATE','/api/files':'FILES','/api/preflight':'PREFLIGHT'}[self.path]);data['hostOnly']=True;self.reply(status,data)
            else:self.reply(404,{'error':'Not found'})
        def do_POST(self):
            if not self.allow():return
            if self.path not in ['/api/command','/api/approval']:self.reply(404,{'error':'Not found'});return
            if self.headers.get('Origin')!=f'http://127.0.0.1:{args.port}' or self.headers.get('X-CSRF-Token')!=csrf:self.reply(403,{'error':'Same-origin CSRF required'});return
            try:
                length=int(self.headers.get('Content-Length','0'))
                if not 0<length<=192:raise ValueError('Body bound')
                rawbody=self.rfile.read(length);body=rawbody.decode('ascii');request_id=self.headers.get('X-Request-ID','')
                if '\n' in body or '\r' in body or not request_id.isalnum() or len(request_id)!=16:raise ValueError('Invalid line')
            except (ValueError,UnicodeError):self.reply(400,{'error':'Invalid bounded request'});return
            if not self.parsed(rawbody):return
            if self.path=='/api/approval':
                if body not in ['kind=stop','kind=z']:self.reply(400,{'error':'Approval kind invalid'});return
                status,data=rpc('APPROVE '+body[5:])
            else:status,data=rpc('CMD '+request_id+' '+body)
            self.reply(status,data)
    try:
        with http.server.ThreadingHTTPServer(('127.0.0.1',args.port),Handler) as server:
            print(f'HOST ONLY native preview http://127.0.0.1:{args.port} — login review / host-only; no devices',flush=True);server.serve_forever()
    except KeyboardInterrupt:pass
    finally:
        process.terminate();process.wait(timeout=3)

if __name__=='__main__':main()

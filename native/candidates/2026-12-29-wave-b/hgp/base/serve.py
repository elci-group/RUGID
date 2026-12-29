from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler
import os
os.chdir(os.path.dirname(os.path.abspath(__file__)))
SimpleHTTPRequestHandler.extensions_map.update({'.mjs':'text/javascript','.js':'text/javascript'})
print('Hackney GP: http://localhost:8765  (Ctrl+C to stop)')
ThreadingHTTPServer(('127.0.0.1',8765),SimpleHTTPRequestHandler).serve_forever()

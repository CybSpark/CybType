"""Fetch only official pinned MIT React/ReactDOM UMD files for isolated CI.

No npm install, lifecycle scripts, broad archive extraction, or production
extension dependency. Archive integrity and served bytes are both pinned.
"""
import argparse
import hashlib
import pathlib
import tarfile
import io
import urllib.request

PACKAGES={
    "react":("18.3.1","c12fa1020252851d0a844bcf240adfb8f54dd7e1f3d6dd18ea7e632eb1906e46f8bab80f13fd11bdefb590c075bffa16807826e1621c57e8bb176a53563fb689","d949f1c3687aedadcedac85261865f29b17cd273997e7f6b2bfc53b2f9d4c4dd"),
    "react-dom":("18.3.1","e66e2740aa7ead945bd3d2cd1f9f463380714e1f76e75ff295b2886e97bb4e91b17c9fbd92fe812e42c15c88e3b296e06e720136a948db7b519d3593d2c9d423","35f4f974f4b2bcd44da73963347f8952e341f83909e4498227d4e26b98f66f0d"),
}
MAX_ARCHIVE=3_000_000
MAX_MEMBER=500_000

def extract_fixture(out):
    out.mkdir(parents=True,exist_ok=False)
    for name,(version,digest,js_digest) in PACKAGES.items():
        uri=f"https://registry.npmjs.org/{name}/-/{name}-{version}.tgz"
        with urllib.request.urlopen(uri,timeout=60) as response:
            data=response.read(MAX_ARCHIVE+1)
        assert len(data)<=MAX_ARCHIVE and hashlib.sha512(data).hexdigest()==digest,name
        with tarfile.open(fileobj=io.BytesIO(data)) as archive:
            def checked(membername):
                member=archive.getmember(membername)
                assert member.isfile() and member.size<MAX_MEMBER
                return archive.extractfile(member).read()
            js=checked(f"package/umd/{name}.production.min.js")
            assert hashlib.sha256(js).hexdigest()==js_digest,name
            (out/(name+".js")).write_bytes(js)
            (out/(name+".LICENSE")).write_bytes(checked("package/LICENSE"))
    print("Verified pinned React and ReactDOM 18.3.1 test assets and MIT notices.")

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("out",type=pathlib.Path)
    args=parser.parse_args()
    extract_fixture(args.out)

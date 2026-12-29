"""Download only pinned official MIT CodeMirror 5 test-only assets."""
import argparse, hashlib, io, pathlib, tarfile, urllib.request
VERSION="5.65.16"
TAR_SHA512="6ebdb52e36264a554bd2f1423d63df8735024f7e0533fa4074aeeb4486706b4aebb6b21da2dbcfe0e8781941ecbb613722b40c09f4642ff7cddf2b4c371550be"
ASSETS={
    "codemirror.js":("package/lib/codemirror.js","0644e6418c4129c9584b9b772b8b8bdb0b4fbab1efd848a98baf1fe147381f22"),
    "codemirror.css":("package/lib/codemirror.css","eb494ea972d2661ef86f7f6ac656dd6786d721e49c9c1b46e1eb967e4b6f9bf3"),
    "LICENSE":("package/LICENSE","168a4becc968f5001e2ee2e0291b6e4daabafc1894a11ade1e11d56e96096e07"),
}
def extract(out):
    out.mkdir(parents=True,exist_ok=False)
    uri=f"https://registry.npmjs.org/codemirror/-/codemirror-{VERSION}.tgz"
    with urllib.request.urlopen(uri,timeout=60) as response:
        data=response.read(4_000_001)
    assert len(data)<=4_000_000 and hashlib.sha512(data).hexdigest()==TAR_SHA512
    with tarfile.open(fileobj=io.BytesIO(data)) as archive:
        for name,(path,digest) in ASSETS.items():
            member=archive.getmember(path)
            assert member.isfile() and member.size<1_000_000
            value=archive.extractfile(member).read()
            assert hashlib.sha256(value).hexdigest()==digest,name
            (out/name).write_bytes(value)
    print("Verified official CodeMirror 5.65.16 test-only JS/CSS and MIT notice.")
if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("out",type=pathlib.Path)
    extract(parser.parse_args().out)

"""Fetch only pinned official MIT ProseMirror ESM fixtures for isolated CI.
No package install, extraction of arbitrary paths, lifecycle scripts or runtime
extension dependency. SHA-512 digests match registry integrity metadata.
"""
import argparse
import hashlib
import pathlib
import tarfile
import tempfile
import urllib.request

PACKAGES={
    "prosemirror-view":("1.40.0","d86decbd7d02af5b098e40ff0d85927b771f57954f55304ec48f57404196243144a6c65bfe0878315dbd72dbfe389c764455f804bb74f62fbacda18cfe57640b","5d99a18312cc34879afee645cc92f91fba0e55730daa1b5478fd9d44a5591880"),
    "prosemirror-model":("1.25.0","ffc5d49b159fd29923d819ada991d8262a5304c1c87558eebc5cccbc4a31aedc863667ef76106247062dfde170cb6c00f43b415b744baaf6678eeac49076850b","ed283da84d1a35cdd3fb072b6c1dce31ffd0f1e1677f4552c76a6760aee30e55"),
    "prosemirror-state":("1.4.3","82814a39155bbcfb8041a5e1a5b7a624544a2766a2c6bf8064c1a2aae8aa2b16ae702ea19691cd6475a0cf947b752e2ba078b0abdbc372d13ffc267efa8d16d5","846f82e7dfc7bfaa2ba8bc93f2c0b620cf0c78324a49163bdf5bcc64e4ba4293"),
    "prosemirror-transform":("1.10.3","36187ffb591919120d6c41e656edfda329e171aa788564ecfc1954ecd9f15a3dfe974aa2f08d66bbaeefea631d11efe5b43f211ef538155e8f1e20b0d954a933","d1798915c79a829cc96c88a399e46734db993bbee6b552ca6c085bbfa1d0f199"),
    "orderedmap":("2.1.1","4ef016c62d270ded63febb4c7167088fde3e15f7ba9fbce1a30df7878d122b19ac9a8cece9dcff7be11a8f299fa0570777bb31367f321ccf3cdfdba2c4c395ea","c7cbbd34481992a8cf81dfa8951567ad5a586ab3f69511c92bedbe2241fb8969"),
}
MAX_ARCHIVE=2_000_000
MAX_MEMBER=1_000_000

def extract_fixture(out,cache=None):
    out.mkdir(parents=True,exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="cybtype-pm-fixture-") as directory:
        for name,(version,digest,js_digest) in PACKAGES.items():
            path=pathlib.Path(directory)/(name+".tgz")
            if cache is not None:
                source=cache/(name+".tgz")
                assert source.stat().st_size<=MAX_ARCHIVE
                data=source.read_bytes()
            else:
                uri=f"https://registry.npmjs.org/{name}/-/{name}-{version}.tgz"
                with urllib.request.urlopen(uri,timeout=60) as response:
                    data=response.read(MAX_ARCHIVE+1)
            assert len(data)<=MAX_ARCHIVE and hashlib.sha512(data).hexdigest()==digest,name
            path.write_bytes(data)
            with tarfile.open(path) as archive:
                def checked(membername):
                    member=archive.getmember(membername)
                    assert member.isfile() and member.size<MAX_MEMBER
                    return archive.extractfile(member).read()
                js=checked("package/dist/index.js")
                assert hashlib.sha256(js).hexdigest()==js_digest,name
                (out/(name+".js")).write_bytes(js)
                (out/(name+".LICENSE")).write_bytes(checked("package/LICENSE"))
    print("Verified pinned ProseMirror ESM test assets and MIT notices.")

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("out",type=pathlib.Path)
    parser.add_argument("--cache",type=pathlib.Path)
    args=parser.parse_args()
    extract_fixture(args.out,args.cache)

#!/bin/sh
# image.sh - build an OCI image with mkimage.py, check it with standard tools, unpack it.
D=/var/lib/lab9; rm -rf $D; mkdir -p $D; cd $D
python3 /lab/lab09/mkimage.py /srv/images/busybox img v1
echo "### the image layout"; find img -type f | sort | sed 's/^/  /'
echo "### index.json"; cat img/index.json
echo "### the manifest, found through the index"
M=$(python3 -c "import json; print(json.load(open('img/index.json'))['manifests'][0]['digest'].split(':')[1])")
cat img/blobs/sha256/$M; echo
echo "### integrity: every blob's name is its digest"
for f in img/blobs/sha256/*; do [ "$(sha256sum < $f | cut -d' ' -f1)" = "$(basename $f)" ] && echo "  ok  $(basename $f | cut -c1-16)..." || echo "  BAD $f"; done
echo "### what skopeo makes of it"
skopeo inspect oci:img:v1 | python3 -c "import json,sys; d=json.load(sys.stdin); print('  digest', d['Digest'][:23]+'...', 'layers', len(d['Layers']), 'arch', d['Architecture'], 'os', d['Os'])"
skopeo copy -q oci:img:v1 docker-archive:img.tar:lab/hello:v1 && echo "  converted to a docker-archive tarball: $(du -h img.tar | cut -f1)"
echo "### unpack it into a runtime bundle with umoci"
umoci unpack --image img:v1 bundle 2>&1 | tail -2
ls bundle | sed 's/^/  bundle: /'
echo "  /etc in the unpacked rootfs: $(ls bundle/rootfs/etc | tr '\n' ' ')"
echo "  process.args in the generated config.json: $(python3 -c "import json; print(json.load(open('bundle/config.json'))['process']['args'])")"
echo "### tamper with a layer and try again"
L2=$(python3 -c "import json; print(json.load(open('img/blobs/sha256/$M'))['layers'][1]['digest'].split(':')[1])")
printf 'X' | dd of=img/blobs/sha256/$L2 bs=1 seek=100 conv=notrunc status=none
umoci unpack --image img:v1 bundle2 2>&1 | tail -1 | cut -c1-160
skopeo copy -q oci:img:v1 dir:copy 2>&1 | tail -1 | cut -c1-200

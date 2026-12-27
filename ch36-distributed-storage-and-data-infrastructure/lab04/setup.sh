#!/bin/bash
# setup.sh - bootstrap a small Ceph cluster on this one machine: one monitor, one manager and three OSDs,
# each OSD pretending to be on its own host (CRUSH location host=nodeN) and storing data with BlueStore
# in a 3 GiB file that stands in for its disk.  Everything lives under /var/lib/ceph-lab; teardown.sh removes it.
set -e
pkill -9 -f "ceph-(mon|mgr|osd)" || true; sleep 1
CEPH="python3.12 /usr/bin/ceph"
D=/var/lib/ceph-lab; rm -rf $D /etc/ceph/ceph.conf; mkdir -p $D/mon/ceph-a $D/mgr/ceph-x $D/disks /etc/ceph /var/log/ceph-lab; rm -f /var/log/ceph-lab/*
FSID=$(uuidgen)
cat > /etc/ceph/ceph.conf <<CONF
[global]
fsid = $FSID
mon_initial_members = a
mon_host = 127.0.0.1
public_network = 127.0.0.0/8
auth_cluster_required = cephx
auth_service_required = cephx
auth_client_required = cephx
osd_pool_default_size = 3
osd_pool_default_min_size = 2
mon_allow_pool_delete = true
mon_osd_down_out_interval = 15
auth_allow_insecure_global_id_reclaim = false
mon_data_avail_warn = 10
osd_memory_target = 939524096
log_file = /var/log/ceph-lab/\$name.log
run_dir = $D/run
[mon]
mon_data = $D/mon/ceph-\$id
[mgr]
mgr_data = $D/mgr/ceph-\$id
[osd]
osd_data = $D/osd/ceph-\$id
bluestore_block_path = $D/disks/osd-\$id.img
bluestore_block_size = 3221225472
bluestore_block_create = true
CONF
mkdir -p $D/run
# keys: the monitor's, the admin's, the OSD bootstrap key
ceph-authtool --create-keyring $D/mon.keyring --gen-key -n mon. --cap mon 'allow *' >/dev/null
ceph-authtool --create-keyring /etc/ceph/ceph.client.admin.keyring --gen-key -n client.admin \
  --cap mon 'allow *' --cap osd 'allow *' --cap mds 'allow *' --cap mgr 'allow *' >/dev/null
ceph-authtool $D/mon.keyring --import-keyring /etc/ceph/ceph.client.admin.keyring >/dev/null
monmaptool --create --add a 127.0.0.1 --fsid $FSID $D/monmap >/dev/null
ceph-mon --mkfs -i a --monmap $D/monmap --keyring $D/mon.keyring
ceph-mon -i a
$CEPH mon enable-msgr2
$CEPH auth get-or-create mgr.x mon 'allow profile mgr' osd 'allow *' mds 'allow *' > $D/mgr/ceph-x/keyring
ceph-mgr -i x
for n in 0 1 2; do
  U=$(uuidgen); ID=$($CEPH osd new $U)
  mkdir -p $D/osd/ceph-$ID
  $CEPH auth get-or-create osd.$ID mon 'allow profile osd' mgr 'allow profile osd' osd 'allow *' > $D/osd/ceph-$ID/keyring
  ceph-osd -i $ID --mkfs --osd-uuid $U >/dev/null 2>&1
  $CEPH config set osd.$ID crush_location "host=node$ID root=default"
  ceph-osd -i $ID
done
for i in $(seq 60); do $CEPH osd stat 2>/dev/null | grep -q "3 up" && break; sleep 2; done
$CEPH osd stat

#!/bin/sh
# teardown.sh - stop the lab cluster and delete its data
pkill -9 -f "ceph-(mon|mgr|osd)"; sleep 1
rm -rf /var/lib/ceph-lab /etc/ceph/ceph.conf /etc/ceph/ceph.client.admin.keyring

#!/bin/bash
protobuf_path=$1
sed -i 's#internal/pkg/proto#proto#g' $protobuf_path/proto/collect/*
sed -i 's#internal/pkg/proto#proto#g' $protobuf_path/proto/north/*
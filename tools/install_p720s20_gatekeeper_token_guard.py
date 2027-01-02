#!/usr/bin/env python3
import sys
from pathlib import Path


def replace_one(text: str, old: str, new: str, name: str) -> str:
    count = text.count(old)
    if count != 1:
        raise SystemExit(f"unexpected {name} source state: {count} matches")
    return text.replace(old, new, 1)


if len(sys.argv) != 2:
    raise SystemExit(f"usage: {sys.argv[0]} DECRYPT_CPP")

path = Path(sys.argv[1])
text = path.read_text()
marker = "P720S20: reject an empty Gatekeeper hardware auth token"

if marker in text:
    print(f"P720S20 Gatekeeper token guard already installed in {path}")
    raise SystemExit(0)

# The AOSP 16 vold Decrypt.cpp tries an AIDL Gatekeeper first and falls back to
# the HIDL 1.0 service (which is what the stock Unisoc recovery starts). Only
# the HIDL callback can return an empty payload, so the guard tracks whether
# verify() actually delivered a usable token before unwrapSyntheticPasswordBlob.

text = replace_one(
    text,
    "\t\t\tGKResponse gkResponse;\n\t\t\tif (aidl_gk_device) {",
    f"\t\t\tGKResponse gkResponse;\n\t\t\t// {marker}.\n"
    "\t\t\tbool gatekeeper_token_added = false;\n\t\t\tif (aidl_gk_device) {",
    "Gatekeeper response declaration",
)

text = replace_one(
    text,
    "\t\t\t\t\t\t\t\t\t  [&gkResponse]\n",
    "\t\t\t\t\t\t\t\t\t  [&gkResponse, &gatekeeper_token_added]\n",
    "Gatekeeper HIDL callback capture",
)

text = replace_one(
    text,
    "\t\t\t\t\t\t\t\t\t\t\t\tprintf(\"GateKeeper status ok\\n\");\n"
    "\t\t\t\t\t\t\t\t\t\t\t\tgkResponse = GKResponse::ok({rsp.data.begin(), rsp.data.end()});\n",
    "\t\t\t\t\t\t\t\t\t\t\t\tprintf(\"GateKeeper status ok\\n\");\n"
    "\t\t\t\t\t\t\t\t\t\t\t\tgkResponse = GKResponse::ok({rsp.data.begin(), rsp.data.end()});\n"
    f"\t\t\t\t\t\t\t\t\t\t\t\t// {marker}.\n"
    "\t\t\t\t\t\t\t\t\t\t\t\tif (gkResponse.payload().size() < sizeof(hw_auth_token_t)) {\n"
    "\t\t\t\t\t\t\t\t\t\t\t\t\tprintf(\"gatekeeper returned an invalid hardware auth token\\n\");\n"
    "\t\t\t\t\t\t\t\t\t\t\t\t\tgkResponse = GKResponse::error();\n"
    "\t\t\t\t\t\t\t\t\t\t\t\t}\n",
    "Gatekeeper HIDL payload",
)

text = replace_one(
    text,
    "\t\t\t\t\tif (service == NULL) {\n"
    "\t\t\t\t\t\tprintf(\"error: could not connect to keystore service\\n\");\n"
    "\t\t\t\t\t\tALOGE(\"error: could not connect to keystore service\\n\");\n"
    "\t\t\t\t\t}\n"
    "\t\t\t\t\tauto binder_result = service->addAuthToken(authToken);\n",
    "\t\t\t\t\tif (service == NULL) {\n"
    "\t\t\t\t\t\tprintf(\"error: could not connect to keystore authorization service\\n\");\n"
    "\t\t\t\t\t\tALOGE(\"error: could not connect to keystore authorization service\\n\");\n"
    "\t\t\t\t\t\treturn Free_Return(retval, weaver_key, &pwd);\n"
    "\t\t\t\t\t}\n"
    "\t\t\t\t\tauto binder_result = service->addAuthToken(authToken);\n"
    "\t\t\t\t\tif (!binder_result.isOk()) {\n"
    "\t\t\t\t\t\tprintf(\"failed to add Gatekeeper hardware auth token: %s\\n\",\n"
    "\t\t\t\t\t\t\t\tbinder_result.getDescription().c_str());\n"
    "\t\t\t\t\t\treturn Free_Return(retval, weaver_key, &pwd);\n"
    "\t\t\t\t\t}\n"
    "\t\t\t\t\tgatekeeper_token_added = true;\n",
    "Keystore authorization",
)

text = replace_one(
    text,
    "\t\t\t\tfree(gk_pwd_token);\n"
    "\t\t\t\tif (!hwRet.isOk()) {\n"
    "\t\t\t\t\tprintf(\"gatekeeper verification failed\\n\");\n"
    "\t\t\t\t\treturn Free_Return(retval, weaver_key, &pwd);\n"
    "\t\t\t\t}\n",
    "\t\t\t\tfree(gk_pwd_token);\n"
    "\t\t\t\tif (!hwRet.isOk() || !gatekeeper_token_added) {\n"
    "\t\t\t\t\tprintf(\"gatekeeper verification did not provide a usable hardware auth token\\n\");\n"
    "\t\t\t\t\treturn Free_Return(retval, weaver_key, &pwd);\n"
    "\t\t\t\t}\n",
    "Gatekeeper HIDL result",
)

path.write_text(text)
print(f"Installed P720S20 Gatekeeper hardware auth token guard in {path}")

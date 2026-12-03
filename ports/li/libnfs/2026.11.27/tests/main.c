#include <nfsc/libnfs.h>
#include <nfsc/libnfs-raw.h>
#include <nfsc/libnfs-raw-mount.h>
#include <nfsc/libnfs-raw-nfs.h>
#include <nfsc/libnfs-raw-nfs4.h>
#include <nfsc/libnfs-raw-nlm.h>
#include <nfsc/libnfs-raw-nsm.h>
#include <nfsc/libnfs-raw-portmap.h>
#include <nfsc/libnfs-raw-rquota.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

/* No sockets: the CI sandboxes may forbid them, so no check needs a server. */

static int failures = 0;

static void check(int ok, const char *what, int line)
{
	if (!ok) {
		fprintf(stderr, "main.c:%d: FAIL %s\n", line, what);
		failures++;
	}
}
#define CHECK(x) check((x) != 0, #x, __LINE__)

static int str_eq(const char *got, const char *want)
{
	return got != NULL && strcmp(got, want) == 0;
}

/* XDR reads and writes 32-bit words in place, so the buffer is aligned. */
static uint32_t words[32];
#define BUF ((char *)words)

static void encode_start(ZDR *zdr)
{
	memset(words, 0xff, sizeof words);
	zdrmem_create(zdr, BUF, sizeof words, ZDR_ENCODE);
}

static void decode_start(ZDR *zdr, const unsigned char *in, uint32_t n)
{
	memcpy(words, in, n);
	zdrmem_create(zdr, BUF, n, ZDR_DECODE);
}

static int encoded(ZDR *zdr, const unsigned char *want, uint32_t n)
{
	return zdr_getpos(zdr) == n && memcmp(BUF, want, n) == 0;
}

static void test_context(void)
{
	struct nfs_context *nfs = nfs_init_context();

	CHECK(nfs != NULL);
	if (nfs == NULL) {
		return;
	}
	CHECK(nfs_get_version(nfs) == NFS_V3);
	CHECK(nfs_get_readmax(nfs) == 1048576);
	CHECK(nfs_get_writemax(nfs) == 1048576);
	CHECK(nfs_get_readdir_maxcount(nfs) == 8192);
	CHECK(nfs_get_timeout(nfs) == 60000);
	CHECK(nfs_get_poll_timeout(nfs) == 100);

	/* Transfer sizes are clamped and rounded down to 4 KiB. */
	nfs_set_readmax(nfs, 70000);
	CHECK(nfs_get_readmax(nfs) == 69632);
	nfs_set_readmax(nfs, 300 * 1024 * 1024);
	CHECK(nfs_get_readmax(nfs) == 8384512);
	nfs_set_writemax(nfs, 5000);
	CHECK(nfs_get_writemax(nfs) == 8192);
	nfs_set_writemax(nfs, 300 * 1024 * 1024);
	CHECK(nfs_get_writemax(nfs) == 104857600);

	nfs_set_timeout(nfs, 1234);
	CHECK(nfs_get_timeout(nfs) == 1234);
	nfs_set_poll_timeout(nfs, 250);
	CHECK(nfs_get_poll_timeout(nfs) == 250);

	CHECK(nfs_set_version(nfs, NFS_V4) == 0);
	CHECK(nfs_get_version(nfs) == NFS_V4);
	CHECK(nfs_set_version(nfs, NFS_V4_2) == 0);
	CHECK(nfs_get_version(nfs) == NFS_V4_2);
	CHECK(nfs_set_version(nfs, NFS_V4_1) == 0);
	CHECK(nfs_get_version(nfs) == NFS_V4_1);
	CHECK(nfs_set_version(nfs, 7) == -1);
	CHECK(str_eq(nfs_get_error(nfs), "NFS version 7 is not supported"));

	nfs_destroy_context(nfs);
}

static void expect_url_error(const char *url, const char *error)
{
	struct nfs_context *nfs = nfs_init_context();
	struct nfs_url *parsed;

	CHECK(nfs != NULL);
	if (nfs == NULL) {
		return;
	}
	parsed = nfs_parse_url_full(nfs, url);
	CHECK(parsed == NULL);
	CHECK(str_eq(nfs_get_error(nfs), error));
	if (!str_eq(nfs_get_error(nfs), error)) {
		fprintf(stderr, "  %s: got \"%s\"\n", url, nfs_get_error(nfs));
	}
	nfs_destroy_url(parsed);
	nfs_destroy_context(nfs);
}

/* A NULL error means the URL must parse. */
static void expect_url(const char *url, const char *error)
{
	struct nfs_context *nfs;
	struct nfs_url *parsed;

	if (error != NULL) {
		expect_url_error(url, error);
		return;
	}
	nfs = nfs_init_context();
	CHECK(nfs != NULL);
	if (nfs == NULL) {
		return;
	}
	parsed = nfs_parse_url_full(nfs, url);
	CHECK(parsed != NULL);
	if (parsed == NULL) {
		fprintf(stderr, "  %s: \"%s\"\n", url, nfs_get_error(nfs));
	}
	nfs_destroy_url(parsed);
	nfs_destroy_context(nfs);
}

static void test_urls(void)
{
	struct nfs_context *nfs = nfs_init_context();
	struct nfs_url *url;

	CHECK(nfs != NULL);
	if (nfs == NULL) {
		return;
	}

	url = nfs_parse_url_full(nfs, "nfs://server.example/export/dir/file.txt");
	CHECK(url != NULL);
	if (url != NULL) {
		CHECK(str_eq(url->server, "server.example"));
		CHECK(str_eq(url->path, "/export/dir"));
		CHECK(str_eq(url->file, "/file.txt"));
		CHECK(url->port == 0);
		nfs_destroy_url(url);
	}

	url = nfs_parse_url_dir(nfs, "nfs://server.example/export/dir");
	CHECK(url != NULL);
	if (url != NULL) {
		CHECK(str_eq(url->path, "/export/dir"));
		CHECK(url->file == NULL);
		nfs_destroy_url(url);
	}

	url = nfs_parse_url_incomplete(nfs, "nfs://server.example");
	CHECK(url != NULL);
	if (url != NULL) {
		CHECK(str_eq(url->server, "server.example"));
		CHECK(url->path == NULL);
		CHECK(url->file == NULL);
		nfs_destroy_url(url);
	}

	url = nfs_parse_url_full(nfs, "nfs://alice@server.example/my%20export/a%3Fb.txt");
	CHECK(url != NULL);
	if (url != NULL) {
		CHECK(str_eq(url->server, "server.example"));
		CHECK(str_eq(url->path, "/my export"));
		CHECK(str_eq(url->file, "/a?b.txt"));
		nfs_destroy_url(url);
	}

	url = nfs_parse_url_full(nfs, "nfs://server.example/export/f"
	                         "?version=4.2&rsize=70000&wsize=5000&timeo=150");
	CHECK(url != NULL);
	if (url != NULL) {
		CHECK(str_eq(url->file, "/f"));
		CHECK(nfs_get_version(nfs) == NFS_V4_2);
		CHECK(nfs_get_readmax(nfs) == 69632);
		CHECK(nfs_get_writemax(nfs) == 8192);
		CHECK(nfs_get_timeout(nfs) == 15000);
		nfs_destroy_url(url);
	}

	/* A port in the URL stays with the context. */
	url = nfs_parse_url_full(nfs, "nfs://server.example:2050/export/f");
	CHECK(url != NULL);
	if (url != NULL) {
		CHECK(str_eq(url->server, "server.example"));
		CHECK(str_eq(url->path, "/export"));
		CHECK(url->port == 2050);
		nfs_destroy_url(url);
	}
	nfs_destroy_context(nfs);

	expect_url_error("http://server.example/export/f", "Invalid URL specified");
	expect_url_error("nfs://server.example", "Incomplete or invalid URL specified.");
	expect_url_error("nfs:///export/f", "Invalid server string");
	expect_url_error("nfs://server.example:70000/export/f", "Invalid port number");
	expect_url_error("nfs://server.example/ex%00port/f", "Invalid URL: escaped NUL");
	expect_url("nfs://server.example/export/f?bogus=1", "Unknown url argument : bogus");
	expect_url("nfs://server.example/export/f?timeo=50", "timeo cannot be less than 100: 50");
	expect_url("nfs://server.example/export/f?version=5", "NFS version 5 is not supported");
	expect_url("nfs://server.example/export/f?version=4.3", "NFS version 4.3 is not supported");
	expect_url("nfs://server.example/export/f?proto=udp", "Unknown/unsupported proto : udp");
	expect_url("nfs://server.example/export/f?proto=rdma", "libnfs was built without RDMA support");

	/* Binding to an interface and Kerberos are compiled in where the build has them. */
#if defined(__linux__) || (defined(__APPLE__) && TARGET_OS_OSX)
	expect_url("nfs://server.example/export/f?if=lo0", NULL);
#else
	expect_url("nfs://server.example/export/f?if=lo0", "Unknown url argument : if");
#endif
#if defined(__APPLE__) && TARGET_OS_OSX
	expect_url("nfs://server.example/export/f?sec=krb5p", NULL);
	expect_url("nfs://server.example/export/f?sec=krb6", "Unknown/unsupported sec type : krb6");
#else
	expect_url("nfs://server.example/export/f?sec=krb5p", "Unknown url argument : sec");
#endif
}

static void test_status(void)
{
	CHECK(str_eq(nfsstat3_to_str(NFS3_OK), "NFS3_OK"));
	CHECK(str_eq(nfsstat3_to_str(NFS3ERR_NOENT), "NFS3ERR_NOENT"));
	CHECK(str_eq(nfsstat3_to_str(12345), "unknown nfs error"));
	CHECK(nfsstat3_to_errno(NFS3_OK) == 0);
	CHECK(nfsstat3_to_errno(NFS3ERR_NOENT) == -ENOENT);
	CHECK(nfsstat3_to_errno(NFS3ERR_DQUOT) == -ERANGE);
	CHECK(nfsstat3_to_errno(12345) == -ERANGE);

	CHECK(str_eq(nfsstat4_to_str(NFS4ERR_ACCESS), "NFS4ERR_ACCESS"));
	CHECK(str_eq(nfsstat4_to_str(NFS4ERR_BADZDR), "NFS4ERR_BADZDR"));
	CHECK(str_eq(nfsstat4_to_str(12345), "unknown nfsv4 error"));
	CHECK(nfsstat4_to_errno(NFS4ERR_ACCESS) == -EACCES);
	CHECK(nfsstat4_to_errno(NFS4ERR_BADZDR) == -EINVAL);
	CHECK(nfsstat4_to_errno(12345) == -ERANGE);

	CHECK(str_eq(mountstat3_to_str(MNT3ERR_NOENT), "MNT3ERR_NOENT"));
	CHECK(str_eq(mountstat3_to_str(99), "unknown mount stat"));
	CHECK(mountstat3_to_errno(MNT3ERR_NOENT) == -EPERM);
	CHECK(mountstat3_to_errno(MNT3ERR_NAMETOOLONG) == -E2BIG);
}

static void test_nfs3_xdr(void)
{
	static const unsigned char fh_bytes[] = {
		0, 0, 0, 5, 0xde, 0xad, 0xbe, 0xef, 0x01, 0, 0, 0
	};
	static const unsigned char fh_short[] = {
		0, 0, 0, 5, 0xde, 0xad, 0xbe, 0xef
	};
	static const unsigned char diropargs_bytes[] = {
		0, 0, 0, 4, 1, 2, 3, 4, 0, 0, 0, 3, 'a', 'b', 'c', 0
	};
	static const unsigned char fattr_bytes[] = {
		0, 0, 0, 1, 0, 0, 0x01, 0xa4, 0, 0, 0, 1, 0, 0, 0x03, 0xe8,
		0, 0, 0, 0x64, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 0,
		0, 0, 0x10, 0, 0, 0, 0, 7, 0, 0, 0, 9, 1, 2, 3, 4,
		5, 6, 7, 8, 0, 0, 0, 0, 0, 0, 0, 0x2a, 0, 0, 0, 1,
		0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0, 4, 0, 0, 0, 5,
		0, 0, 0, 6
	};
	static const unsigned char acl_bytes[] = {
		0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 1, 0, 0, 0, 1,
		0, 0, 0, 2, 0, 0, 0x03, 0xe8, 0, 0, 0, 6, 0, 0, 0, 0,
		0, 0, 0, 0
	};
	/* An ACE count beyond the bytes that follow it. */
	static const unsigned char acl_lying[] = {
		0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 1, 0, 1, 0, 0,
		0, 0, 0, 2, 0, 0, 0x03, 0xe8, 0, 0, 0, 6, 0, 0, 0, 0,
		0, 0, 0, 0
	};
	char fh_data[65];
	char dir_data[4];
	char file_name[4];
	ZDR zdr;
	nfs_fh3 fh;
	diropargs3 args;
	fattr3 attr;
	GETACL3resok acl;

	memcpy(fh_data, "\xde\xad\xbe\xef\x01", 5);
	fh.data.data_len = 5;
	fh.data.data_val = fh_data;
	encode_start(&zdr);
	CHECK(zdr_nfs_fh3(&zdr, &fh));
	CHECK(encoded(&zdr, fh_bytes, sizeof fh_bytes));
	zdr_destroy(&zdr);

	/* NFS3_FHSIZE is 64 bytes. */
	memset(fh_data, 0, sizeof fh_data);
	fh.data.data_len = 65;
	encode_start(&zdr);
	CHECK(!zdr_nfs_fh3(&zdr, &fh));
	zdr_destroy(&zdr);

	memset(&fh, 0, sizeof fh);
	decode_start(&zdr, fh_bytes, sizeof fh_bytes);
	CHECK(zdr_nfs_fh3(&zdr, &fh));
	CHECK(fh.data.data_len == 5);
	CHECK(fh.data.data_val != NULL && memcmp(fh.data.data_val, "\xde\xad\xbe\xef\x01", 5) == 0);
	CHECK(zdr_getpos(&zdr) == 12);
	zdr_destroy(&zdr);

	memset(&fh, 0, sizeof fh);
	decode_start(&zdr, fh_short, sizeof fh_short);
	CHECK(!zdr_nfs_fh3(&zdr, &fh));
	zdr_destroy(&zdr);

	memcpy(dir_data, "\x01\x02\x03\x04", 4);
	memcpy(file_name, "abc", 4);
	args.dir.data.data_len = 4;
	args.dir.data.data_val = dir_data;
	args.name = file_name;
	encode_start(&zdr);
	CHECK(zdr_diropargs3(&zdr, &args));
	CHECK(encoded(&zdr, diropargs_bytes, sizeof diropargs_bytes));
	zdr_destroy(&zdr);

	memset(&args, 0, sizeof args);
	decode_start(&zdr, diropargs_bytes, sizeof diropargs_bytes);
	CHECK(zdr_diropargs3(&zdr, &args));
	CHECK(args.dir.data.data_len == 4);
	CHECK(str_eq(args.name, "abc"));
	zdr_destroy(&zdr);

	memset(&attr, 0, sizeof attr);
	attr.type = NF3REG;
	attr.mode = 0644;
	attr.nlink = 1;
	attr.uid = 1000;
	attr.gid = 100;
	attr.size = ((uint64_t)1 << 32) | 2;
	attr.used = 4096;
	attr.rdev.specdata1 = 7;
	attr.rdev.specdata2 = 9;
	attr.fsid = ((uint64_t)0x01020304 << 32) | 0x05060708;
	attr.fileid = 42;
	attr.atime.seconds = 1;
	attr.atime.nseconds = 2;
	attr.mtime.seconds = 3;
	attr.mtime.nseconds = 4;
	attr.ctime.seconds = 5;
	attr.ctime.nseconds = 6;
	encode_start(&zdr);
	CHECK(zdr_fattr3(&zdr, &attr));
	CHECK(encoded(&zdr, fattr_bytes, sizeof fattr_bytes));
	zdr_destroy(&zdr);

	memset(&attr, 0, sizeof attr);
	decode_start(&zdr, fattr_bytes, sizeof fattr_bytes);
	CHECK(zdr_fattr3(&zdr, &attr));
	CHECK(attr.type == NF3REG);
	CHECK(attr.mode == 0644);
	CHECK(attr.size == (((uint64_t)1 << 32) | 2));
	CHECK(attr.fsid == (((uint64_t)0x01020304 << 32) | 0x05060708));
	CHECK(attr.ctime.nseconds == 6);
	zdr_destroy(&zdr);

	memset(&acl, 0, sizeof acl);
	decode_start(&zdr, acl_bytes, sizeof acl_bytes);
	CHECK(zdr_GETACL3resok(&zdr, &acl));
	CHECK(acl.attr.attributes_follow == 0);
	CHECK(acl.mask == 7);
	CHECK(acl.ace_count == 1);
	CHECK(acl.ace.ace_len == 1);
	CHECK(acl.ace.ace_val != NULL && acl.ace.ace_val[0].type == NFSACL_TYPE_USER);
	CHECK(acl.ace.ace_val != NULL && acl.ace.ace_val[0].id == 1000);
	CHECK(acl.ace.ace_val != NULL && acl.ace.ace_val[0].perm == 6);
	CHECK(acl.default_ace.default_ace_len == 0);
	zdr_destroy(&zdr);

	memset(&acl, 0, sizeof acl);
	decode_start(&zdr, acl_lying, sizeof acl_lying);
	CHECK(!zdr_GETACL3resok(&zdr, &acl));
	zdr_destroy(&zdr);
}

static void test_other_xdr(void)
{
	static const unsigned char stateid_bytes[] = {
		0, 0, 0, 7, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11
	};
	static const unsigned char mountres_bytes[] = {
		0, 0, 0, 0, 0, 0, 0, 4, 0x0a, 0x0b, 0x0c, 0x0d,
		0, 0, 0, 2, 0, 0, 0, 1, 0, 0, 0, 6
	};
	static const unsigned char mapping_bytes[] = {
		0, 0x01, 0x86, 0xa3, 0, 0, 0, 3, 0, 0, 0, 6, 0, 0, 0x08, 0x01
	};
	static const unsigned char holder_bytes[] = {
		0, 0, 0, 1, 0, 0, 0, 0x2a, 0, 0, 0, 5, 'o', 'w', 'n', 'e',
		'r', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10, 0, 0, 0, 0, 1,
		0, 0, 0, 0
	};
	static const unsigned char my_id_bytes[] = {
		0, 0, 0, 3, 'b', 'o', 'x', 0, 0, 0x01, 0x86, 0xb5,
		0, 0, 0, 4, 0, 0, 0, 0x10
	};
	static const unsigned char quota_bytes[] = {
		0, 0, 0, 7, '/', 'e', 'x', 'p', 'o', 'r', 't', 0, 0, 0, 0x03, 0xe8
	};
	char owner[6];
	char host[4];
	char path[8];
	int i;
	ZDR zdr;
	stateid4 stateid;
	mountres3 mountres;
	pmap2_mapping mapping;
	nlm4_holder holder;
	nsm_my_id my_id;
	GETQUOTA1args quota;

	stateid.seqid = 7;
	for (i = 0; i < 12; i++) {
		stateid.other[i] = (char)i;
	}
	encode_start(&zdr);
	CHECK(zdr_stateid4(&zdr, &stateid));
	CHECK(encoded(&zdr, stateid_bytes, sizeof stateid_bytes));
	zdr_destroy(&zdr);

	memset(&mountres, 0, sizeof mountres);
	decode_start(&zdr, mountres_bytes, sizeof mountres_bytes);
	CHECK(zdr_mountres3(&zdr, &mountres));
	CHECK(mountres.fhs_status == MNT3_OK);
	CHECK(mountres.mountres3_u.mountinfo.fhandle.fhandle3_len == 4);
	CHECK(mountres.mountres3_u.mountinfo.auth_flavors.auth_flavors_len == 2);
	CHECK(mountres.mountres3_u.mountinfo.auth_flavors.auth_flavors_val != NULL
	      && mountres.mountres3_u.mountinfo.auth_flavors.auth_flavors_val[1] == 6);
	zdr_destroy(&zdr);

	mapping.prog = 100003;
	mapping.vers = 3;
	mapping.prot = 6;
	mapping.port = 2049;
	encode_start(&zdr);
	CHECK(zdr_pmap2_mapping(&zdr, &mapping));
	CHECK(encoded(&zdr, mapping_bytes, sizeof mapping_bytes));
	zdr_destroy(&zdr);

	memcpy(owner, "owner", 6);
	holder.exclusive = 1;
	holder.svid = 42;
	holder.oh = owner;
	holder.l_offset = 4096;
	holder.l_len = (uint64_t)1 << 32;
	encode_start(&zdr);
	CHECK(zdr_nlm4_holder(&zdr, &holder));
	CHECK(encoded(&zdr, holder_bytes, sizeof holder_bytes));
	zdr_destroy(&zdr);

	memcpy(host, "box", 4);
	my_id.my_name = host;
	my_id.my_prog = 100021;
	my_id.my_vers = 4;
	my_id.my_proc = 16;
	encode_start(&zdr);
	CHECK(zdr_nsm_my_id(&zdr, &my_id));
	CHECK(encoded(&zdr, my_id_bytes, sizeof my_id_bytes));
	zdr_destroy(&zdr);

	memcpy(path, "/export", 8);
	quota.export = path;
	quota.uid = 1000;
	encode_start(&zdr);
	CHECK(zdr_GETQUOTA1args(&zdr, &quota));
	CHECK(encoded(&zdr, quota_bytes, sizeof quota_bytes));
	zdr_destroy(&zdr);
}

static void test_rpc(void)
{
	static const unsigned char cred_tail[] = {
		0, 0, 0, 3, 'b', 'o', 'x', 0, 0, 0, 0x03, 0xe8, 0, 0, 0, 0x64,
		0, 0, 0, 2, 0, 0, 0, 0x0a, 0, 0, 0, 0x14
	};
	static const unsigned char call_head[] = {
		1, 2, 3, 4, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0x01, 0x86, 0xa3,
		0, 0, 0, 3, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0x20
	};
	static const unsigned char verf_none[] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	static const unsigned char reply_bytes[] = {
		1, 2, 3, 4, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 0, 0, 0x5f, 0x5e, 0x10, 0, 0, 0, 0, 0x2a
	};
	static const unsigned char denied_bytes[] = {
		0, 0, 0, 7, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 5
	};
	static const unsigned char call_bytes[] = {
		0, 0, 0, 9, 0, 0, 0, 0
	};
	uint32_t gids[17];
	struct nfs_context *nfs = nfs_init_context();
	struct rpc_context *rpc;
	struct AUTH *auth;
	struct rpc_msg msg;
	nfstime3 time3;
	ZDR zdr;

	CHECK(nfs != NULL);
	if (nfs == NULL) {
		return;
	}
	rpc = nfs_get_rpc_context(nfs);

	auth = authnone_create();
	CHECK(auth != NULL);
	if (auth != NULL) {
		CHECK(auth->ah_cred.oa_flavor == AUTH_NONE);
		CHECK(auth->ah_cred.oa_length == 0);
		auth_destroy(auth);
	}

	/* RFC 5531 allows 16 supplementary groups. */
	memset(gids, 0, sizeof gids);
	CHECK(authunix_create("box", 1000, 100, 17, gids) == NULL);

	gids[0] = 10;
	gids[1] = 20;
	auth = authunix_create("box", 1000, 100, 2, gids);
	CHECK(auth != NULL);
	if (auth == NULL) {
		nfs_destroy_context(nfs);
		return;
	}
	CHECK(auth->ah_cred.oa_flavor == AUTH_UNIX);
	CHECK(auth->ah_cred.oa_length == 32);
	/* The first word is a timestamp. */
	CHECK(memcmp(auth->ah_cred.oa_base + 4, cred_tail, sizeof cred_tail) == 0);

	memset(&msg, 0, sizeof msg);
	msg.xid = 0x01020304;
	msg.direction = CALL;
	msg.body.cbody.rpcvers = RPC_MSG_VERSION;
	msg.body.cbody.prog = 100003;
	msg.body.cbody.vers = 3;
	msg.body.cbody.proc = 1;
	msg.body.cbody.cred = auth->ah_cred;
	msg.body.cbody.verf = auth->ah_verf;
	encode_start(&zdr);
	CHECK(zdr_callmsg(rpc, &zdr, &msg));
	CHECK(zdr_getpos(&zdr) == 72);
	CHECK(memcmp(BUF, call_head, sizeof call_head) == 0);
	CHECK(memcmp(BUF + 36, cred_tail, sizeof cred_tail) == 0);
	CHECK(memcmp(BUF + 64, verf_none, sizeof verf_none) == 0);
	zdr_destroy(&zdr);
	auth_destroy(auth);

	memset(&msg, 0, sizeof msg);
	memset(&time3, 0, sizeof time3);
	msg.body.rbody.reply.areply.reply_data.results.where = (caddr_t)&time3;
	msg.body.rbody.reply.areply.reply_data.results.proc = (zdrproc_t)zdr_nfstime3;
	decode_start(&zdr, reply_bytes, sizeof reply_bytes);
	CHECK(zdr_replymsg(rpc, &zdr, &msg));
	CHECK(msg.xid == 0x01020304);
	CHECK(msg.direction == REPLY);
	CHECK(msg.body.rbody.stat == MSG_ACCEPTED);
	CHECK(msg.body.rbody.reply.areply.stat == SUCCESS);
	CHECK(time3.seconds == 0x5f5e1000);
	CHECK(time3.nseconds == 42);
	zdr_destroy(&zdr);

	memset(&msg, 0, sizeof msg);
	decode_start(&zdr, denied_bytes, sizeof denied_bytes);
	CHECK(zdr_replymsg(rpc, &zdr, &msg));
	CHECK(msg.body.rbody.stat == MSG_DENIED);
	CHECK(msg.body.rbody.reply.rreply.stat == AUTH_ERROR);
	CHECK(msg.body.rbody.reply.rreply.reject_data.stat == AUTH_TOOWEAK);
	zdr_destroy(&zdr);

	memset(&msg, 0, sizeof msg);
	decode_start(&zdr, call_bytes, sizeof call_bytes);
	CHECK(!zdr_replymsg(rpc, &zdr, &msg));
	CHECK(str_eq(rpc_get_error(rpc), "libnfs_rpc_msg unexpected DIRECTION 0"));
	zdr_destroy(&zdr);

	nfs_destroy_context(nfs);
}

int main(void)
{
	test_context();
	test_urls();
	test_status();
	test_nfs3_xdr();
	test_other_xdr();
	test_rpc();
	if (failures != 0) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	puts("libnfs: all checks passed");
	return 0;
}

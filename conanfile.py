from conans import ConanFile, CMake, tools
from conans.errors import ConanInvalidConfiguration
from conans.tools import os_info, SystemPackageTool
from conan.tools.files import replace_in_file
import semver
import os, datetime
required_conan_version = ">=1.33.0"


def get_version():
    git = tools.Git()
    try:
        # If the last commit is not a tag, git.get_tag() returns None
        if git.get_tag() != None:
            return git.get_tag()
        else:
            return ("%s_%s" % (git.get_branch(), git.get_revision()[0:7])).replace(' ','').replace('(','').replace(')','')
    except:
        return ""
def get_debian_version():
    git = tools.Git()
    try:
        # If the last commit is not a tag, git.get_tag() returns None
        if git.get_tag() != None:
            return git.get_tag()
        else:
            return ("0.0.0-%s%s" % (git.get_branch(), git.get_revision()[0:7])).replace(' ', '').replace('(', '').replace(')', '').replace('_', '')
    except:
        return "0.0.0"


class shm_serviceConan(ConanFile):
    name = "ivshm"
    branch = "master"
    url = "https://codeup.sinsegye.com.cn/automation/so/mom/ivshm.git"
    generators = "cmake", "cmake_find_package", "cmake_paths"
    settings = "os", "arch", "compiler", "build_type"
    debian_version = ""
    _cmake = None
    options = {
        "shared": [True, False],
        "fPIC": [True, False],
        "no_main": [True, False],
    }
    default_options = {
        "shared": True,
        "fPIC": True,
        "no_main": False,
    }

    @property
    def _cmake_install_base_path(self):
        return "cmake"
    def init(self):
        try:
            self._semver = semver.semver(get_version(), False)
        except:
            self._semver = semver.semver(get_debian_version(), False)
        self.version = self._semver.version
        self.debian_version = self._semver.version

    def source(self):
        self.run("git clone https://GIT_ACCESS_TOKEN:%s@codeup.sinsegye.com.cn/automation/so/mom/ivshm.git && cd ivshm && git checkout %s" %
                 (tools.get_env("GIT_ACCESS_TOKEN"), self.branch))

    def system_requirements(self):
        installer = SystemPackageTool()
        # installer.install("tofrodos")

    def requirements(self):
        if self.settings.os == "Linux":
            self.requires("glib/2.78.3")
            self.requires("qemu/9.0.1")
        self.requires("slog/0.0.5@sinsegye/stable")
        self.requires("benchmark/1.8.3")
        # self.requires("spdlog/1.12.0")

    def strip_pe(self, dir):
        if self.settings.build_type == "Debug":
            return
        for parent, dirnames, filenames in os.walk(dir):
            for filename in filenames:
                # CMD: strip -s libxxx.so
                abs_fp = os.path.join(parent, filename)
                with open(abs_fp, 'rb') as fp:
                    flag1 = fp.read(4)
                if flag1 == b'\x7fELF':
                    try:
                        subprocess.run(
                            [("strip -s %s" % (os.path.join(parent, filename)))], check=True, shell=True)
                    except subprocess.CalledProcessError as e:
                        self.output.error("strip %s failed! %s" % (
                            os.path.join(parent, filename), e))
    def _configure_cmake(self):
        if self._cmake:
            return self._cmake
        self._cmake = CMake(self)
        if self.settings.os == "Windows":
            self._cmake.definitions["SLOG_BUILD_WINDOWS_LIBS"] = self.settings.os
        self._cmake.definitions["CMAKE_BUILD_TYPE"] = self.settings.build_type
        self._cmake.definitions["BUILD_SHARED_LIBS"]  = self.default_options["shared"]
        self._cmake.definitions["BUILD_UNITTEST"] = True if self.settings.build_type == "Debug" else False
        self._cmake.definitions["SHM_SERVICE_VERSION_MAJOR"] = self._semver.major
        self._cmake.definitions["SHM_SERVICE_VERSION_MINOR"] = self._semver.minor
        self._cmake.definitions["SHM_SERVICE_VERSION_PATCH"] = self._semver.patch
        if self._semver.prerelease:
            self._cmake.definitions["SHM_SERVICE_VERSION_PRERELEASE"] = '.'.join(str(e) for e in self._semver.prerelease)
        if self._semver.build:
            build_str=('.'.join(str(e) for e in self._semver.build))
            # if build_str != self.channel:
            #     raise ConanInvalidConfiguration("Semver version(%s) is not equal to current branch(%s)" % (build_str,self.channel))
            self._cmake.definitions["SHM_SERVICE_VERSION_BUILD"] = build_str
        self._cmake.configure(source_folder=self.source_folder)
        return self._cmake

    def build(self):
        cmake = self._configure_cmake()
        cmake.build()
        cmake.install()

    def __release_version(self):
        with open(f"{self.name}.version", "w") as f:
            f.write("{} version:\n".format(self.name))
            f.write("\tBuild Type: {}\n".format(self.settings.build_type))
            f.write(
                "\tSettings: \n\t\t{}".format(
                    "\t\t".join(f"{key}: {value}\n" for key, value in self.settings.items())
                )
            )
            f.write(
                "\tBuild Time: {}\n".format(
                    datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
                )
            )
            f.write("\tGit Commit: {}\n".format(self.version))

    def package(self):
        if self.settings.os == "Linux":
            self.__release_version()
            self.copy("ivshmem-client", src=os.path.join(self.deps_cpp_info["qemu"].rootpath, "contrib/ivshmem-client"), dst="bin")
            self.copy("ivshmem-server", src=os.path.join(self.deps_cpp_info["qemu"].rootpath, "contrib/ivshmem-server"), dst="bin")
            self.copy("ivshmem-server", src=os.path.join(self.deps_cpp_info["qemu"].rootpath, "contrib/ivshmem-server"), dst="bin")

            self.copy("*", src="doc",dst="doc/ivshm_interface")
            self.copy("*.version", src="", dst="etc/version", symlinks=True)
            replace_in_file(self, os.path.join(self.package_folder, "debian", "changelog"),
                            "{VERSION}",
                            self.debian_version)
            with tools.chdir(os.path.join(self.package_folder)):
                self.run("dpkg-buildpackage  -b --no-sign ")

            self.copy("*.deb*", src=os.path.join(self.package_folder, ".."),
                    dst="deb", keep_path=False)
        self.copy("*.dll*", src="bin",dst="lib")
        self.copy("*.pdb*", src="bin",dst="lib")

    def imports(self):
        self.copy("*.so*", src="lib", dst="lib")

    def deploy(self):
        self.copy("*", src="lib", dst="lib")
        self.copy("*", src="include", dst="include")
        self.copy("*", src="deb", dst="deb")
        
    def package_info(self):
        self.cpp_info.names["cmake_find_package"] = "ivshm"
        self.cpp_info.includedirs = ["include"]
        self.cpp_info.libs = tools.collect_libs(self)




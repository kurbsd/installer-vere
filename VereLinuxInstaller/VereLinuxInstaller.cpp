#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <memory>

// Utility: Convert string to lowercase
std::string to_lower(const std::string& str) {
    std::string s = str;
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}

// Utility: Run shell command, check for success
void run_command(const std::string& cmd) {
    std::cout << "[!RUNNING] " << cmd << std::endl;
    int ret = system(cmd.c_str());
    if (ret != 0) {
        std::cerr << "Command Failed! -> " << cmd << std::endl;
        exit(1);
    }
}

// Utility: Prompt user input with validation
std::string prompt(const std::string& question, const std::vector<std::string>& valid_responses = {}) {
    std::string answer;
    while (true) {
        std::cout << question;
        std::getline(std::cin, answer);
        answer = to_lower(answer);
        if (valid_responses.empty() || std::find(valid_responses.begin(), valid_responses.end(), answer) != valid_responses.end()) {
            break;
        }
        else {
            std::cout << "Invalid response. Try again.\n";
        }
    }
    return answer;
}

// List available disks with detailed info
struct DiskInfo {
    std::string name;
    std::string size;
    std::string model;
};

std::vector<DiskInfo> list_disks() {
    std::vector<DiskInfo> disks;

    // Use lsblk with more info
    std::string cmd = "lsblk -d -o NAME,SIZE,MODEL | grep 'sd\\|nvme\\|vd'"; // filter common disk types
    std::array<char, 256> buffer;
    std::shared_ptr<FILE> pipe(popen(cmd.c_str(), "r"), pclose);
    if (!pipe) return disks;

    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        std::string line(buffer.data());
        // Parse the line
        size_t pos1 = line.find(' ');
        if (pos1 == std::string::npos) continue;
        size_t pos2 = line.find(' ', pos1 + 1);
        if (pos2 == std::string::npos) continue;

        std::string name = line.substr(0, pos1);
        std::string size = line.substr(pos1 + 1, pos2 - pos1 - 1);
        std::string model = line.substr(pos2 + 1);

        // Remove trailing spaces/newlines
        name.erase(std::find_if(name.rbegin(), name.rend(), [](int ch) {
            return !std::isspace(ch);
            }).base(), name.end());
        size.erase(std::find_if(size.rbegin(), size.rend(), [](int ch) {
            return !std::isspace(ch);
            }).base(), size.end());
        model.erase(std::find_if(model.rbegin(), model.rend(), [](int ch) {
            return !std::isspace(ch);
            }).base(), model.end());

        disks.push_back({ "/dev/" + name, size, model });
    }
    return disks;
}

// Display disks with details
void display_disks(const std::vector<DiskInfo>& disks) {
    std::cout << "Available disks:\n";
    for (size_t i = 0; i < disks.size(); ++i) {
        std::cout << i + 1 << ". " << disks[i].name
            << " | Size: " << disks[i].size
            << " | Model: " << disks[i].model << "\n";
    }
}

// Partition disk
void part_disk(const std::string& disk) {
    run_command("parted --script " + disk + " mklabel gpt");
    run_command("parted --script " + disk + " mkpart primary fat32 1MiB 512MiB");
    run_command("parted --script " + disk + " mkpart primary ext4 512MiB 100%");
    run_command("mkfs.fat -F32 " + disk + "1");
    run_command("mkfs.ext4 " + disk + "2");
    run_command("mount " + disk + "2 /mnt");
}

// Install base system
void install_base_system() {
    run_command("pacstrap /mnt base linux linux-firmware");
    run_command("genfstab -U /mnt >> /mnt/etc/fstab");
}

// Configure chroot
void chroot_configure() {
    run_command("arch-chroot /mnt /bin/bash -c 'echo Hello from chroot!'");
    // Extend with your setup scripts
}

// Check if already installed
bool is_already_installed() {
    std::string check_cmd = "[ -f /etc/verelinux/installed.txt ] && echo INSTALLED || echo NOTINSTALLED";
    FILE* pipe = popen(check_cmd.c_str(), "r");
    if (!pipe) return false;
    char buffer[128];
    if (fgets(buffer, sizeof(buffer), pipe)) {
        pclose(pipe);
        return std::string(buffer).find("INSTALLED") != std::string::npos;
    }
    return false;
}

int main() {
    if (is_already_installed()) {
        std::cout << "VereLinux is already installed.\n";
        return 0;
    }

    auto disks = list_disks();
    if (disks.empty()) {
        std::cerr << "No disks found. Exiting.\n";
        return 1;
    }

    // Convert DiskInfo to display
    std::vector<DiskInfo> disks_detailed = list_disks();

    display_disks(disks_detailed);

    std::string input = prompt("Select disk to install on (number): ");
    int disk_idx = std::stoi(input) - 1;
    if (disk_idx < 0 || disk_idx >= (int)disks_detailed.size()) {
        std::cerr << "Invalid selection.\n";
        return 1;
    }

    std::string selected_disk = disks_detailed[disk_idx].name;

    std::string confirm = prompt("Proceed with disk " + selected_disk + "? (yes/no): ", { "yes", "no" });
    if (confirm != "yes") {
        std::cout << "Cancelled.\n";
        return 0;
    }

    // Proceed with partitioning and installation
    part_disk(selected_disk);
    install_base_system();
    chroot_configure();

    // Mark installed
    run_command("mkdir -p /etc/verelinux");
    run_command("echo TRUE > /etc/verelinux/installed.txt");

    std::cout << "Installation finished!\n";

    return 0;
}

// {

	// TODO: Display all of the disks available.

	// TODO: Validate input, then run partition commands.
	// TODO: Display which disk we are using.
	// TODO: Add a confirmation message, and await
	// response.

	// TODO: Proceed with copying files.
	// TODO: Invoke scripts.
	// TODO: Invoke installation process.
	// TODO: On successful installation, make
	// a file in `/etc/verelinux/installed.txt`
	// with the content of `TRUE`. 

	// The system will check on boot for that
	// file, if it is there, do not invoke installation
	// manager, if it's not there, invoke.

// }

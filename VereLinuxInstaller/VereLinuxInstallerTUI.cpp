#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <memory>

using namespace std;

// Utility: Convert string to lowercase
string to_lower(const string& str) {
    string s = str;
    transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}

// Utility: Run shell command, check for success
void run_command(const string& cmd) {
    cout << "[!RUNNING] " << cmd << endl;
    int ret = system(cmd.c_str());
    if (ret != 0) {
        cerr << "Command Failed! -> " << cmd << endl;
        exit(1);
    }
}

// Utility: Prompt user input with validation
string prompt(const string& question, const vector<string>& valid_responses = {}) {
    string answer;
    while (true) {
        cout << question;
        getline(cin, answer);
        answer = to_lower(answer);
        if (valid_responses.empty() || find(valid_responses.begin(), valid_responses.end(), answer) != valid_responses.end()) {
            break;
        }
        else {
            cout << "Invalid response. Try again.\n";
        }
    }
    return answer;
}

// List available disks using lsblk
vector<string> list_disks() {
    vector<string> disks;
    string cmd = "lsblk -d -o NAME,TYPE | grep 'disk'";
    array<char, 128> buffer;
    shared_ptr<FILE> pipe(popen(cmd.c_str(), "r"), pclose);
    if (!pipe) return disks;

    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        string line(buffer.data());
        auto pos = line.find(' ');
        if (pos != string::npos) {
            string name = line.substr(0, pos);
            disks.push_back("/dev/" + name);
        }
    }
    return disks;
}

// Partition disk
void part_disk(const string& disk) {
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
    string check_cmd = "[ -f /etc/verelinux/installed.txt ] && echo INSTALLED || echo NOTINSTALLED";
    FILE* pipe = popen(check_cmd.c_str(), "r");
    if (!pipe) return false;
    char buffer[128];
    if (fgets(buffer, sizeof(buffer), pipe)) {
        pclose(pipe);
        return string(buffer).find("INSTALLED") != string::npos;
    }
    return false;
}

// Display main menu
void show_main_menu() {
    cout << "=== VereLinux Installer ===\n";
    cout << "1. Check for existing installation\n";
    cout << "2. List disks\n";
    cout << "3. Install on selected disk\n";
    cout << "4. Exit\n";
}

int main() {
    if (is_already_installed()) {
        cout << "VereLinux is already installed.\n";
        return 0;
    }

    int choice = 0;

    while (true) {
        show_main_menu();
        std::string input = prompt("Select an option (1-4): ");
        choice = stoi(input);

        switch (choice) {
        case 1:
            if (is_already_installed())
                cout << "Detected existing installation.\n";
            else
                cout << "No existing installation found.\n";
            break;

        case 2: {
            auto disks = list_disks();
            if (disks.empty()) {
                cout << "No disks found.\n";
            }
            else {
                cout << "Available disks:\n";
                for (size_t i = 0; i < disks.size(); ++i)
                    cout << i + 1 << ". " << disks[i] << "\n";
            }
            break;
        }

        case 3: {
            auto disks = list_disks();
            if (disks.empty()) {
                cout << "No disks available.\n";
                break;
            }
            cout << "Select a disk to install on:\n";
            for (size_t i = 0; i < disks.size(); ++i)
                cout << i + 1 << ". " << disks[i] << "\n";

            std::string disk_choice_str = prompt("Enter number: ");
            int disk_idx = stoi(disk_choice_str) - 1;
            if (disk_idx < 0 || disk_idx >= (int)disks.size()) {
                cout << "Invalid selection.\n";
                break;
            }
            std::string disk = disks[disk_idx];

            std::string confirm = prompt("Proceed with disk " + disk + "? (yes/no): ", { "yes", "no" });
            if (confirm != "yes") {
                cout << "Cancelled.\n";
                break;
            }

            // Proceed with installation steps
            part_disk(disk);
            install_base_system();
            chroot_configure();

            // Mark installed
            run_command("mkdir -p /etc/verelinux");
            run_command("echo TRUE > /etc/verelinux/installed.txt");
            cout << "Installation complete!\n";
            break;
        }

        case 4:
            cout << "Exiting.\n";
            return 0;

        default:
            cout << "Invalid option.\n";
        }
    }

    return 0;
}
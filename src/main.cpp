#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <unistd.h>
#include <sys/wait.h>

std::vector<std::string> tokenize(const std::string& str, const std::string& delimiters) {
	std::vector<std::string> tokens;
	size_t start = 0, end;

	while ((end = str.find_first_of(delimiters, start)) != std::string::npos) {
		if (end > start) {
			tokens.push_back(str.substr(start, end - start));
		}
		start = end + 1;
	}

	if (start < str.length()) {
		tokens.push_back(str.substr(start));
	}

	return tokens;
}

int main() {
	// Flush after every std::cout / std:cerr
	std::cout << std::unitbuf;
	std::cerr << std::unitbuf;

	std::string input;

	while (1) {
		std::cout << "$ ";
		std::getline(std::cin, input);

		auto res = tokenize(input, " ");

		if (res[0] == "echo") {
			for (int i = 1; i < res.size(); i++) {
				std::cout << res[i] << ((i == res.size() - 1) ? '\n' : ' ');
			}
		}
		else if (res[0] == "exit") {
			break;
		}
		else if (res[0] == "pwd") {
			std::filesystem::path currentDir = std::filesystem::current_path();
			std::cout << currentDir.string() << std::endl;
		}
		else if (res[0] == "cd") {
			if(res[1] == "~") {
				const char* path = std::getenv("HOME");
				std::filesystem::current_path(path);
			}
			else if (std::filesystem::exists(res[1])) {
				std::filesystem::current_path(res[1]);
			}
			else{
				std::cout<<"cd: "<<res[1]<<": No such file or directory"<<std::endl;
			}
		}
		else if (res[0] == "type") {
			if (res[1] == "echo" || res[1] == "cd" || res[1] == "exit" || res[1] == "type" || res[1] == "pwd") {
				std::cout << res[1] << " is a shell builtin" << std::endl;
			}
			else {
				const char* path = std::getenv("PATH");
				auto paths = tokenize(path, ":");
				bool is_find = false;

				for (const auto& p : paths) {
					std::filesystem::path full = std::filesystem::path(p) / res[1];

					if (access(full.c_str(), X_OK) == 0) {
						is_find = true;
						std::cout << res[1] << " is " << full.string() << std::endl;
						break;
					}
				}
				if (!is_find) {
					std::cout << res[1] << ": not found" << std::endl;
				}
			}
		}
		else {

			const char* path = std::getenv("PATH");
			auto paths = tokenize(path, ":");
			bool is_find = false;

			for (const auto& p : paths) {
				std::filesystem::path full = std::filesystem::path(p) / res[0];
				if (access(full.c_str(), X_OK) == 0) {
					is_find = true;

					pid_t pid = fork();
    				if (pid == 0) {
    				    std::vector<char*> cargs;
						
						for (int i = 0; i < res.size(); i++) {
							cargs.push_back((char*)res[i].c_str());
						}
    				    
						cargs.push_back(nullptr);
    				    execv(full.c_str(), cargs.data());

    				} 
					else {
						int status;
    				    waitpid(pid, &status, 0);    
					} 

					break;
				}
			}

			if(!is_find){
				for (int i = 0; i < res.size(); i++) {
					std::cout << res[i] << ((i == res.size() - 1) ? '\0' : ' ');
				}
				std::cout << ": command not found" << std::endl;
			}
		}
	}

	return 0;
}
